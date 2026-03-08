#ifndef BP_ROUTING_BASE_H
#define BP_ROUTING_BASE_H

/**
 * \file bp-routing-base.h
 * \brief Abstract DTN routing interface used by the Bundle Protocol Agent.
 *
 * ═══════════════════════════════════════════════════════════════
 * HOW THIS INTERFACES WITH YOUR CGR MODULE
 * ═══════════════════════════════════════════════════════════════
 *
 * The BundleProtocolAgent calls DtnRoutingBase::ComputeRoutes() whenever
 * it needs to forward a bundle. Your CGR module must be wrapped in a class
 * that inherits DtnRoutingBase and overrides ComputeRoutes().
 *
 * See bp-cgr-adapter.h for a ready-to-use wrapper skeleton. You only need
 * to fill in the body of CgrAdapter::ComputeRoutes() to call your CGR API.
 *
 *  BPA                   DtnRoutingBase          Your CGR module
 *   |                         |                        |
 *   |-- ComputeRoutes(b) ---> |                        |
 *   |                         |--- cgr.Route(...) ---> |
 *   |                         |<-- vector<RouteEntry>  |
 *   |<-- vector<RouteEntry> --|                        |
 *   |                         |                        |
 *   | (picks best route,      |                        |
 *   |  calls CLA.SendBundle)  |                        |
 *
 * ═══════════════════════════════════════════════════════════════
 *
 * RouteEntry captures everything the BPA needs to forward a bundle:
 *   - nextHopEid:   EID of the next-hop bundle node.
 *   - nextHopNodeId: ns3 node ID of the next hop (for CLA lookup).
 *   - claName:      Which CLA to use ("udp", "tcp", "ltp").
 *   - earliestTx:   Earliest simulation time to send (contact window start).
 *   - deadline:     Latest time the route is valid.
 *   - confidence:   Route confidence [0.0–1.0] (CGR ETEPR or similar).
 *   - hopCount:     Number of hops to destination.
 */

#include "bp-bundle.h"
#include "ns3/object.h"
#include "ns3/nstime.h"
#include "ns3/node.h"
#include <vector>
#include <string>

namespace ns3 {
namespace dtn {

/**
 * \struct RouteEntry
 * \brief A single candidate route returned by the routing algorithm.
 */
struct RouteEntry
{
    EndpointId  nextHopEid;           ///< EID of the next-hop node
    int32_t     nextHopNodeId {-1};   ///< ns3 node ID (-1 = unknown)
    std::string claName;              ///< "udp", "tcp", or "ltp"
    Time        earliestTx;           ///< earliest time to send on this route
    Time        deadline;             ///< route expires at this sim time
    double      confidence   {1.0};   ///< [0,1] route confidence/probability
    uint32_t    hopCount     {1};     ///< hops to destination

    bool IsValid() const { return !nextHopEid.IsNull() && !claName.empty(); }
};

/**
 * \class DtnRoutingBase
 * \brief Abstract base class for DTN routing algorithms.
 *
 * Concrete subclasses implement ComputeRoutes() to provide routing
 * decisions. The canonical implementation is CgrAdapter which wraps
 * the CGR module.
 */
class DtnRoutingBase : public Object
{
public:
    static TypeId GetTypeId();

    /**
     * \brief Called by the BPA when a bundle needs to be forwarded.
     *
     * \param bundle     The bundle requiring routing.
     * \param localEid   EID of the node running this routing instance.
     * \return           Ordered list of candidate routes (best first).
     *                   Empty list means forwarding is contraindicated.
     */
    virtual std::vector<RouteEntry> ComputeRoutes(
                BundlePtr        bundle,
                const EndpointId&  localEid) = 0;

    /**
     * \brief Notify the routing module that a bundle was successfully
     *        forwarded on a given route. Allows CGR to update its state.
     */
    virtual void NotifyForwardingSuccess(BundlePtr        bundle,
                                         const RouteEntry&  route) {}

    /**
     * \brief Notify the routing module that forwarding failed.
     */
    virtual void NotifyForwardingFailure(BundlePtr        bundle,
                                         const RouteEntry&  route) {}

    /**
     * \brief Set the ns3 node this routing instance is attached to.
     */
    virtual void SetNode(Ptr<Node> node) { m_node = node; }
    Ptr<Node> GetNode() const            { return m_node; }

protected:
    Ptr<Node> m_node;
};

} // namespace dtn
} // namespace ns3

#endif // BP_ROUTING_BASE_H
