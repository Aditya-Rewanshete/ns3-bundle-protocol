#include "bp-agent.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/node.h"
#include "ns3/uinteger.h"
#include "ns3/string.h"

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpAgent");
NS_OBJECT_ENSURE_REGISTERED(BpAgent);

TypeId
BpAgent::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::BpAgent")
        .SetParent<Application>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<BpAgent>()
        .AddAttribute("LocalEid",
                      "This node's bundle endpoint ID",
                      StringValue("dtn:none"),
                      MakeStringAccessor(&BpAgent::SetLocalEidString,
                                         &BpAgent::GetLocalEidString),
                      MakeStringChecker())
        .AddAttribute("ExpirySweepInterval",
                      "How often to sweep for expired bundles",
                      TimeValue(Seconds(10)),
                      MakeTimeAccessor(&BpAgent::m_expirySweepInterval),
                      MakeTimeChecker());
    return tid;
}

BpAgent::BpAgent()
    : m_expirySweepInterval(Seconds(10))
{}

BpAgent::~BpAgent() = default;

// ─── Configuration ────────────────────────────────────────────────────────────

void
BpAgent::SetLocalEid(const EndpointId& eid)
{
    m_localEid = eid;
    NS_LOG_DEBUG("BpAgent: local EID set to " << eid);
}

void
BpAgent::SetRoutingProtocol(Ptr<DtnRoutingBase> routing)
{
    NS_ASSERT_MSG(routing, "BpAgent::SetRoutingProtocol: null routing");
    m_routing = routing;
}

void
BpAgent::AddCla(Ptr<ConvergenceLayerAdapter> cla)
{
    NS_ASSERT_MSG(cla, "BpAgent::AddCla: null CLA");
    auto name = cla->GetClaName();
    m_clas[name] = cla;
    // Wire CLA callbacks to this BPA
    cla->SetReceiveCallback(
        [this](BundlePtr b) { OnBundleReceived(b); });
    cla->SetSendCompleteCallback(
        [this](BundlePtr b, bool ok) { OnSendComplete(b, ok); });
    NS_LOG_INFO("BpAgent: registered CLA '" << name << "'");
}

Ptr<ConvergenceLayerAdapter>
BpAgent::GetCla(const std::string& name) const
{
    auto it = m_clas.find(name);
    return (it != m_clas.end()) ? it->second : nullptr;
}

// ─── StartApplication / StopApplication ──────────────────────────────────────

void
BpAgent::StartApplication()
{
    NS_LOG_INFO("BpAgent: starting on node " << GetNode()->GetId()
                << " localEid=" << m_localEid);

    NS_ASSERT_MSG(m_routing, "BpAgent: no routing protocol set. "
                             "Call SetRoutingProtocol() before simulation start.");
    NS_ASSERT_MSG(!m_clas.empty(), "BpAgent: no CLAs registered. "
                                   "Call AddCla() before simulation start.");
    NS_ASSERT_MSG(!m_localEid.IsNull(), "BpAgent: local EID is null. "
                                        "Call SetLocalEid() before simulation start.");

    // Attach routing to this node
    m_routing->SetNode(GetNode());

    // Start all CLAs
    for (auto& [name, cla] : m_clas)
    {
        cla->SetNode(GetNode());
        cla->StartListening();
    }

    // Schedule expiry sweeps
    ScheduleExpirySweep();
}

void
BpAgent::StopApplication()
{
    NS_LOG_INFO("BpAgent: stopping on node " << GetNode()->GetId());
    m_expirySweepEvent.Cancel();
    for (auto& [name, cla] : m_clas) cla->Stop();
}

// ─── SendBundle (RFC 5050 §5.2) ──────────────────────────────────────────────

std::string
BpAgent::SendBundle(const EndpointId& destEid,
                    Ptr<Packet>       payload,
                    uint64_t          lifetime,
                    bool              custodyReq)
{
    NS_ASSERT_MSG(payload, "BpAgent::SendBundle: null payload");

    auto bundle = MakeBundle();
    BpHeader& hdr = bundle->GetPrimaryHeader();

    hdr.SetVersion(6);
    hdr.SetDestination(destEid);
    hdr.SetSource(m_localEid);
    hdr.SetReportTo(m_localEid);
    hdr.SetCustodian(EndpointId::Null());
    hdr.SetCreationTimestamp(GetDtnNow(), NextSeqNo());
    hdr.SetLifetime(lifetime);
    hdr.SetFlag(BpFlags::DEST_IS_SINGLETON);

    if (custodyReq)
    {
        hdr.SetFlag(BpFlags::CUSTODY_REQUESTED);
        // Step 1 (§5.2): accept custody locally
        bundle->AddConstraint(RC_CUSTODY_ACCEPTED);
        hdr.SetCustodian(m_localEid);
    }

    bundle->SetPayload(payload);
    bundle->AddConstraint(RC_DISPATCH_PENDING);
    bundle->receivedAt = Simulator::Now();

    m_store.Insert(bundle);
    m_statSent++;

    NS_LOG_INFO("BpAgent[" << m_localEid << "]: created bundle "
                << bundle->GetIdentityKey()
                << " dest=" << destEid
                << " size=" << payload->GetSize());

    // Step 3 (§5.2): proceed to dispatch
    DoDispatch(bundle);

    return bundle->GetIdentityKey();
}

// ─── DoDispatch (RFC 5050 §5.3) ──────────────────────────────────────────────

void
BpAgent::DoDispatch(BundlePtr bundle)
{
    NS_LOG_DEBUG("BpAgent[" << m_localEid << "]: dispatching "
                 << bundle->GetIdentityKey());

    // Step 1 (§5.3): if dest is an endpoint we are a member of, deliver locally
    if (bundle->GetDestination() == m_localEid)
    {
        DoLocalDeliver(bundle);
        return;
    }

    // Step 2 (§5.3): forward
    DoForward(bundle);
}

// ─── DoForward (RFC 5050 §5.4) ───────────────────────────────────────────────

void
BpAgent::DoForward(BundlePtr bundle)
{
    // Step 1: add Forward Pending, remove Dispatch Pending
    bundle->AddConstraint(RC_FORWARD_PENDING);
    bundle->RemoveConstraint(RC_DISPATCH_PENDING);

    // Step 2: ask routing module for routes
    auto routes = m_routing->ComputeRoutes(bundle, m_localEid);

    if (routes.empty())
    {
        // §5.4.1: Forwarding contraindicated
        NS_LOG_WARN("BpAgent[" << m_localEid << "]: no route for "
                    << bundle->GetIdentityKey()
                    << " dest=" << bundle->GetDestination());
        
        if (bundle->HasConstraint(RC_CUSTODY_ACCEPTED))
        {
            // §5.4.1: Retain the bundle until its lifetime expires or a route emerges
            bundle->RemoveConstraint(RC_DISPATCH_PENDING);
            bundle->RemoveConstraint(RC_FORWARD_PENDING);
            m_store.DiscardUnconstrainedBundles();
            NS_LOG_INFO("BpAgent[" << m_localEid << "]: retaining in Custody despite no route");
        }
        else
        {
            // §5.4.2: Forwarding failed → delete non-custody bundle
            m_statDropped++;
            DoDelete(bundle, RC_NO_ROUTE);
        }
        return;
    }

    // Pick best route (first in list – routing module is responsible for ordering)
    const RouteEntry& route = routes[0];

    NS_LOG_INFO("BpAgent[" << m_localEid << "]: forwarding "
                << bundle->GetIdentityKey()
                << " to " << route.nextHopEid
                << " via CLA=" << route.claName);

    bundle->nextHopEid    = route.nextHopEid;
    bundle->nextHopNodeId = route.nextHopNodeId;
    bundle->forwardAttempts++;

    // Step 5: send via selected CLA
    Ptr<ConvergenceLayerAdapter> cla = GetCla(route.claName);
    if (!cla)
    {
        NS_LOG_WARN("BpAgent: CLA '" << route.claName << "' not registered");
        m_statDropped++;
        DoDelete(bundle, RC_NO_ROUTE);
        return;
    }

    // If the earliest TX time is in the future, schedule the send
    Time now = Simulator::Now();
    if (route.earliestTx > now)
    {
        Time delay = route.earliestTx - now;
        NS_LOG_DEBUG("BpAgent: deferring send by " << delay.GetSeconds() << "s");
        Simulator::Schedule(delay,
            [this, cla, bundle, route]()
            {
                cla->SendBundle(bundle, route.nextHopEid);
            });
    }
    else
    {
        cla->SendBundle(bundle, route.nextHopEid);
    }
}

// ─── DoLocalDeliver (RFC 5050 §5.7) ──────────────────────────────────────────

void
BpAgent::DoLocalDeliver(BundlePtr bundle)
{
    NS_LOG_INFO("BpAgent[" << m_localEid << "]: delivering "
                << bundle->GetIdentityKey());

    if (m_deliverCb)
    {
        m_deliverCb(bundle->GetSource(),
                    bundle->GetDestination(),
                    bundle->GetPayload());
    }
    else
    {
        NS_LOG_WARN("BpAgent: bundle delivered but no application callback registered");
    }

    m_statDelivered++;

    // Generate "Succeeded" custody signal if we accepted custody (§5.7)
    if (bundle->HasConstraint(RC_CUSTODY_ACCEPTED))
    {
        GenerateCustodySignal(bundle, true, RC_NO_INFO);
        bundle->RemoveConstraint(RC_CUSTODY_ACCEPTED);
    }

    // Remove remaining constraints and discard
    bundle->RemoveConstraint(RC_DISPATCH_PENDING);
    bundle->RemoveConstraint(RC_FORWARD_PENDING);
    DoDiscard(bundle);
}

// ─── OnBundleReceived (CLA callback → RFC 5050 §5.6) ─────────────────────────

void
BpAgent::OnBundleReceived(BundlePtr bundle)
{
    m_statReceived++;

    NS_LOG_INFO("BpAgent[" << m_localEid << "]: received bundle "
                << bundle->GetIdentityKey()
                << " from=" << bundle->GetSource()
                << " dest=" << bundle->GetDestination());

    // Step 1 (§5.6): add Dispatch Pending
    bundle->AddConstraint(RC_DISPATCH_PENDING);
    bundle->receivedAt = Simulator::Now();

    // Step 4 (§5.6): check for custody transfer redundancy
    if (bundle->GetPrimaryHeader().HasFlag(BpFlags::CUSTODY_REQUESTED))
    {
        BundlePtr existing = m_store.Find(*bundle);
        if (existing && existing->HasConstraint(RC_CUSTODY_ACCEPTED))
        {
            NS_LOG_DEBUG("BpAgent: redundant custody reception, generating Failed signal");
            GenerateCustodySignal(bundle, false, 0x03 /* Redundant reception */);
            bundle->RemoveConstraint(RC_DISPATCH_PENDING);
            return;
        }
    }

    // Insert into store (may already be there if we are the source)
    m_store.Insert(bundle);

    // Step 5 (§5.6): dispatch
    DoDispatch(bundle);
}

// ─── OnSendComplete (CLA callback → RFC 5050 §5.4 Step 6) ───────────────────

void
BpAgent::OnSendComplete(BundlePtr bundle, bool success)
{
    NS_LOG_DEBUG("BpAgent[" << m_localEid << "]: send complete for "
                 << bundle->GetIdentityKey() << " success=" << success);

    if (success)
    {
        // Notify routing module
        // Build a minimal RouteEntry for the notification
        RouteEntry re;
        re.nextHopEid    = bundle->nextHopEid;
        re.nextHopNodeId = bundle->nextHopNodeId;
        m_routing->NotifyForwardingSuccess(bundle, re);

        // Step 6 (§5.4): remove Forward Pending
        bundle->RemoveConstraint(RC_FORWARD_PENDING);
        m_store.DiscardUnconstrainedBundles();
    }
    else
    {
        RouteEntry re;
        re.nextHopEid    = bundle->nextHopEid;
        re.nextHopNodeId = bundle->nextHopNodeId;
        m_routing->NotifyForwardingFailure(bundle, re);

        // Forwarding failed: delete bundle
        m_statDropped++;
        DoDelete(bundle, RC_NO_TIMELY_CONTACT);
    }
}

// ─── DoDelete (RFC 5050 §5.13) ───────────────────────────────────────────────

void
BpAgent::DoDelete(BundlePtr bundle, uint8_t reasonCode)
{
    NS_LOG_DEBUG("BpAgent[" << m_localEid << "]: deleting "
                 << bundle->GetIdentityKey()
                 << " reason=0x" << std::hex << (int)reasonCode << std::dec);

    // §5.13 Step 1: if custody accepted and singleton dest, release custody
    if (bundle->HasConstraint(RC_CUSTODY_ACCEPTED))
        bundle->RemoveConstraint(RC_CUSTODY_ACCEPTED);

    // §5.13 Step 2: remove all constraints
    bundle->RemoveConstraint(RC_DISPATCH_PENDING);
    bundle->RemoveConstraint(RC_FORWARD_PENDING);
    bundle->RemoveConstraint(RC_REASSEMBLY_PENDING);
    DoDiscard(bundle);
}

void
BpAgent::DoDiscard(BundlePtr bundle)
{
    m_store.Remove(bundle);
}

// ─── Administrative Records (RFC 5050 §6) ────────────────────────────────────

void
BpAgent::GenerateCustodySignal(BundlePtr bundle, bool success, uint8_t reasonCode)
{
    // In a full implementation this would construct an administrative record
    // (Figure 13) and transmit it to the custodian endpoint.
    // For simulation purposes we log the event.
    NS_LOG_DEBUG("BpAgent[" << m_localEid << "]: custody signal for "
                 << bundle->GetIdentityKey()
                 << " success=" << success
                 << " reason=0x" << std::hex << (int)reasonCode << std::dec);

    // TODO: construct and transmit actual custody signal bundle per RFC 5050 §6.1.2
}

// ─── Expiry sweep (RFC 5050 §5.5) ────────────────────────────────────────────

void
BpAgent::ScheduleExpirySweep()
{
    m_expirySweepEvent = Simulator::Schedule(
        m_expirySweepInterval,
        &BpAgent::DoExpirySweep, this);
}

void
BpAgent::DoExpirySweep()
{
    uint64_t now = GetDtnNow();
    m_store.SweepExpiredBundles(now,
        [this](BundlePtr b)
        {
            NS_LOG_INFO("BpAgent[" << m_localEid << "]: bundle expired: "
                        << b->GetIdentityKey());
            m_statExpired++;
            DoDelete(b, RC_LIFETIME_EXPIRED);
        });
    ScheduleExpirySweep();
}

// ─── Helpers ──────────────────────────────────────────────────────────────────

uint64_t
BpAgent::GetDtnNow() const
{
    // Return simulation time in seconds.
    // For real interoperability add DTN_EPOCH_OFFSET (seconds from
    // 1970-01-01 to 2000-01-01 = 946684800).
    return static_cast<uint64_t>(Simulator::Now().GetSeconds());
}

uint64_t
BpAgent::NextSeqNo()
{
    return ++m_seqNo;
}

} // namespace dtn
} // namespace ns3
