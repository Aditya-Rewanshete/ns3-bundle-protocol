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

    NS_ASSERT_MSG(m_cgr, "CgrAdapter: CGR engine not set");

    uint32_t sourceNodeId = localNodeId;
    for (auto& [nodeId, eid] : m_nodeEidMap)
    {
        if (eid == bundle->GetSource()) { sourceNodeId = nodeId; break; }
    }

    cgr::Bundle cgrBundle;
    cgrBundle.source_node   = sourceNodeId;
    cgrBundle.dest_node     = destNodeId;
    cgrBundle.size          = bundleSize;
    cgrBundle.creation_time = nowSeconds;
    cgrBundle.ttl           = bundleDeadline - nowSeconds;
    cgrBundle.priority      = cgr::BundlePriority::NORMAL;
    cgrBundle.is_critical   = false;

    auto result = m_cgr->compute_route(cgrBundle, nowSeconds);

    if (result.route_found)
    {
        for (const auto& hop : result.proximate_nodes)
        {
            EndpointId nhEid = NodeIdToEid(hop.proximate_node);
            if (!nhEid.IsNull())
            {
                RouteEntry re;
                re.nextHopNodeId = hop.proximate_node;
                re.nextHopEid    = nhEid;
                re.claName       = m_defaultClaName;
                re.earliestTx    = Seconds(nowSeconds); // CGR doesn't currently return this easily, use now
                re.deadline      = Seconds(hop.proj_delivery);
                re.confidence    = 1.0;
                re.hopCount      = hop.network_distance;
                routes.push_back(re);
            }
        }
    }
    //     else
    // {
    //     NS_LOG_DEBUG("CgrAdapter: No route found by CGR!");
    // }

    return routes;
}

// ─── Notifications ────────────────────────────────────────────────────────────

void
CgrAdapter::NotifyForwardingSuccess(BundlePtr bundle, const RouteEntry& route)
{
    NS_LOG_DEBUG("CgrAdapter: forwarding success for " << bundle->GetIdentityKey()
                 << " via " << route.nextHopEid);

    // No-op for now unless CGR engine needs volume tracking
}

void
CgrAdapter::NotifyForwardingFailure(BundlePtr bundle, const RouteEntry& route)
{
    NS_LOG_WARN("CgrAdapter: forwarding failed for " << bundle->GetIdentityKey()
                << " via " << route.nextHopEid);

    // Can optionally exclude neighbors on failure
    // if (m_cgr)
    //     m_cgr->add_excluded_neighbor(bundle->GetDestinationNodeId(), route.nextHopNodeId);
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
