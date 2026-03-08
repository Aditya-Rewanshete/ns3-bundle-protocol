#ifndef BP_CGR_ADAPTER_H
#define BP_CGR_ADAPTER_H

/**
 * \file bp-cgr-adapter.h
 * \brief Adapter that connects the Bundle Protocol Agent to your CGR module.
 *
 * ═══════════════════════════════════════════════════════════════
 * HOW TO WIRE UP YOUR CGR MODULE
 * ═══════════════════════════════════════════════════════════════
 *
 * Step 1 — Include your CGR module header here:
 *
 *   #include "cgr/cgr-engine.h"    // ← your CGR module
 *
 * Step 2 — Add a member:
 *
 *   Ptr<CgrEngine> m_cgr;
 *
 * Step 3 — Fill in CgrAdapter::ComputeRoutes() below to call your
 *          CGR API and translate its results into RouteEntry objects.
 *
 * Step 4 — In your simulation script, do:
 *
 *   auto cgr = CreateObject<CgrAdapter>();
 *   cgr->SetCgrEngine(yourCgrObject);   // ← however you create it
 *   bpHelper.SetRoutingProtocol(cgr);
 *
 * That is all that is needed. The BPA will then call
 * CgrAdapter::ComputeRoutes() every time it needs to forward a bundle.
 *
 * ═══════════════════════════════════════════════════════════════
 * CGR API ASSUMPTIONS (adjust to match your module)
 * ═══════════════════════════════════════════════════════════════
 *
 * The adapter currently assumes your CGR module exposes something like:
 *
 *   struct CgrRoute {
 *       uint32_t    nextHopNodeId;
 *       std::string nextHopEid;
 *       double      arrivalTime;    // seconds (absolute simulation time)
 *       double      confidence;
 *       uint32_t    hopCount;
 *   };
 *
 *   std::vector<CgrRoute> CgrEngine::ComputeRoutes(
 *       uint32_t sourceNodeId,
 *       uint32_t destNodeId,
 *       double   bundleDeadline,   // seconds (absolute sim time)
 *       uint32_t bundleSize        // bytes
 *   );
 *
 * If your API looks different, adjust the body of ComputeRoutes() below.
 * The translation logic is clearly marked with TODO comments.
 */

#include "bp-routing-base.h"
#include <map>
#include <vector>
#include <string>

// ── TODO: include your CGR module header ────────────────────────────────────
// #include "cgr/cgr-engine.h"
// ────────────────────────────────────────────────────────────────────────────

namespace ns3 {
namespace dtn {

class CgrAdapter : public DtnRoutingBase
{
public:
    static TypeId GetTypeId();

    CgrAdapter();
    ~CgrAdapter() override = default;

    // ── TODO: add a setter for your CGR engine object ───────────────────────
    // void SetCgrEngine(Ptr<CgrEngine> cgr) { m_cgr = cgr; }
    // ────────────────────────────────────────────────────────────────────────

    /**
     * \brief Set the CLA name to use for all CGR routes.
     *
     * Typically "ltp" for deep-space or "udp"/"tcp" for terrestrial DTN.
     * Can be overridden per-route in ComputeRoutes() if your CGR module
     * provides per-route CLA hints.
     */
    void SetDefaultClaName(const std::string& name) { m_defaultClaName = name; }

    /**
     * \brief Register the EID for a given ns3 node ID.
     *
     * The adapter uses this to translate CGR's node-ID-based output into
     * the EID-based RouteEntry that the BPA expects.
     */
    void RegisterNodeEid(uint32_t nodeId, const EndpointId& eid)
    { m_nodeEidMap[nodeId] = eid; }
    void RegisterNodeEid(uint32_t nodeId, const std::string& eid)
    { RegisterNodeEid(nodeId, EndpointId(eid)); }

    // ── DtnRoutingBase interface ─────────────────────────────────────────────
    std::vector<RouteEntry> ComputeRoutes(
        BundlePtr       bundle,
        const EndpointId& localEid) override;

    void NotifyForwardingSuccess(BundlePtr       bundle,
                                  const RouteEntry& route) override;
    void NotifyForwardingFailure(BundlePtr       bundle,
                                  const RouteEntry& route) override;

private:
    /**
     * \brief Translate a CGR node ID to a bundle EID using the map.
     * Returns EndpointId::Null() if not found.
     */
    EndpointId NodeIdToEid(uint32_t nodeId) const;

    std::string                        m_defaultClaName {"ltp"};
    std::map<uint32_t, EndpointId>     m_nodeEidMap;

    // ── TODO: add your CGR engine member ───────────────────────────────────
    // Ptr<CgrEngine> m_cgr;
    // ────────────────────────────────────────────────────────────────────────
};

} // namespace dtn
} // namespace ns3

#endif // BP_CGR_ADAPTER_H
