#include "bp-cgr-adapter.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/node.h"
#include "ns3/string.h"
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpCgrAdapter");
NS_OBJECT_ENSURE_REGISTERED(CgrAdapter);

TypeId
CgrAdapter::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::CgrAdapter")
        .SetParent<DtnRoutingBase>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<CgrAdapter>()
        .AddAttribute("DefaultClaName",
                      "CLA to use for CGR routes (udp|tcp|ltp)",
                      StringValue("ltp"),
                      MakeStringAccessor(&CgrAdapter::m_defaultClaName),
                      MakeStringChecker());
    return tid;
}

CgrAdapter::CgrAdapter() = default;

// ─── ComputeRoutes ────────────────────────────────────────────────────────────

std::vector<RouteEntry>
CgrAdapter::ComputeRoutes(BundlePtr bundle, const EndpointId& localEid)
{
    std::vector<RouteEntry> routes;

    NS_ASSERT_MSG(m_node, "CgrAdapter: node not set. Call SetNode() first.");

    uint32_t localNodeId = m_node->GetId();
    double   nowSeconds  = Simulator::Now().GetSeconds();

    // ── Determine destination node ID ────────────────────────────────────────
    // We need to convert the bundle's destination EID to an ns3 node ID.
    // Search our registered EID→nodeId map (reverse lookup).
    uint32_t destNodeId = UINT32_MAX;
    EndpointId destEid  = bundle->GetDestination();
    for (auto& [nodeId, eid] : m_nodeEidMap)
    {
        if (eid == destEid) { destNodeId = nodeId; break; }
    }
    if (destNodeId == UINT32_MAX)
    {
        NS_LOG_WARN("CgrAdapter: unknown destination EID " << destEid
                    << " – no route");
        return routes;
    }

    // ── Bundle delivery deadline ──────────────────────────────────────────────
    // RFC 5050: deadline = creation_time + lifetime (DTN epoch seconds).
    // Convert to simulation seconds for CGR. DTN epoch = 2000-01-01 00:00 UTC.
    // In ns3 simulations the DTN creation time is often set to Simulator::Now()
    // at creation time, so deadline ≈ nowSeconds + lifetime.
    double bundleDeadline = nowSeconds + static_cast<double>(bundle->GetLifetime());
    uint32_t bundleSize   = bundle->GetPayloadSize();

    NS_LOG_DEBUG("CgrAdapter: routing bundle " << bundle->GetIdentityKey()
                 << " dest=" << destEid
                 << " destNodeId=" << destNodeId
                 << " deadline=" << bundleDeadline
                 << " size=" << bundleSize << " bytes");

    // ════════════════════════════════════════════════════════════════════════
    // TODO: CALL YOUR CGR MODULE HERE
    //
    // Replace the stub block below with a call to your CGR engine, e.g.:
    //
    //   NS_ASSERT_MSG(m_cgr, "CgrAdapter: CGR engine not set");
    //
    //   auto cgrRoutes = m_cgr->ComputeRoutes(
    //       localNodeId,    // source
    //       destNodeId,     // destination
    //       bundleDeadline, // deadline in sim seconds
    //       bundleSize      // payload bytes
    //   );
    //
    //   for (auto& cr : cgrRoutes)
    //   {
    //       RouteEntry re;
    //       re.nextHopNodeId = cr.nextHopNodeId;
    //       re.nextHopEid    = NodeIdToEid(cr.nextHopNodeId);
    //       re.claName       = m_defaultClaName;
    //       re.earliestTx    = Seconds(cr.earliestTxTime);   // adjust field name
    //       re.deadline      = Seconds(cr.arrivalTime);       // adjust field name
    //       re.confidence    = cr.confidence;
    //       re.hopCount      = cr.hopCount;
    //       if (re.IsValid()) routes.push_back(re);
    //   }
    //
    // ════════════════════════════════════════════════════════════════════════

    // ── STUB: direct one-hop route (used until real CGR is wired in) ─────────
    // Delivers to destination if it is a direct neighbour.
    {
        EndpointId nhEid = NodeIdToEid(destNodeId);
        if (!nhEid.IsNull())
        {
            RouteEntry re;
            re.nextHopNodeId = destNodeId;
            re.nextHopEid    = nhEid;
            re.claName       = m_defaultClaName;
            re.earliestTx    = Simulator::Now();
            re.deadline      = Seconds(bundleDeadline);
            re.confidence    = 1.0;
            re.hopCount      = 1;
            routes.push_back(re);
            NS_LOG_DEBUG("CgrAdapter STUB: one-hop route to " << nhEid);
        }
    }
    // ─── END STUB ─────────────────────────────────────────────────────────────

    return routes;
}

// ─── Notifications ────────────────────────────────────────────────────────────

void
CgrAdapter::NotifyForwardingSuccess(BundlePtr bundle, const RouteEntry& route)
{
    NS_LOG_DEBUG("CgrAdapter: forwarding success for " << bundle->GetIdentityKey()
                 << " via " << route.nextHopEid);

    // ════════════════════════════════════════════════════════════════════════
    // TODO: inform your CGR engine that this forwarding succeeded.
    // This allows CGR to update contact volume/capacity estimates.
    //
    //   if (m_cgr)
    //       m_cgr->NotifySuccess(m_node->GetId(), route.nextHopNodeId,
    //                            bundle->GetPayloadSize());
    // ════════════════════════════════════════════════════════════════════════
}

void
CgrAdapter::NotifyForwardingFailure(BundlePtr bundle, const RouteEntry& route)
{
    NS_LOG_WARN("CgrAdapter: forwarding failed for " << bundle->GetIdentityKey()
                << " via " << route.nextHopEid);

    // ════════════════════════════════════════════════════════════════════════
    // TODO: inform your CGR engine that this forwarding failed.
    //
    //   if (m_cgr)
    //       m_cgr->NotifyFailure(m_node->GetId(), route.nextHopNodeId);
    // ════════════════════════════════════════════════════════════════════════
}

// ─── Helpers ──────────────────────────────────────────────────────────────────

EndpointId
CgrAdapter::NodeIdToEid(uint32_t nodeId) const
{
    auto it = m_nodeEidMap.find(nodeId);
    return (it != m_nodeEidMap.end()) ? it->second : EndpointId::Null();
}

} // namespace dtn
} // namespace ns3
