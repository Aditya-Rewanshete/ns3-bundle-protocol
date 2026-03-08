#ifndef BP_AGENT_H
#define BP_AGENT_H

/**
 * \file bp-agent.h
 * \brief Bundle Protocol Agent (BPA) – RFC 5050 §3 & §5.
 *
 * BpAgent is an ns3::Application installed on nodes. It implements:
 *   - Bundle transmission (§5.2)
 *   - Bundle dispatching (§5.3)
 *   - Bundle forwarding via the routing module (§5.4)
 *   - Bundle reception (§5.6)
 *   - Local bundle delivery to registered application callbacks (§5.7)
 *   - Bundle expiration sweeping (§5.5)
 *   - Custody transfer (§5.10, singleton endpoints only)
 *   - Administrative record generation: status reports & custody signals (§6)
 *
 * Multiple CLAs can be registered; the routing module selects which one
 * to use for each bundle. The CGR module is plugged in via SetRoutingProtocol().
 *
 * ─────────────────────────────────────────
 * USAGE IN A SIMULATION SCRIPT
 * ─────────────────────────────────────────
 *
 *   BpHelper helper;
 *   helper.SetRoutingProtocol(CreateObject<CgrAdapter>());
 *   helper.Install(nodes);
 *   helper.AddUdpCla(nodes, 4556);
 *
 *   // Send a bundle from node 0 to node 3
 *   Ptr<BpAgent> bpa = nodes.Get(0)->GetApplication(0)->GetObject<BpAgent>();
 *   bpa->SendBundle(EndpointId("dtn://node3/app"), payload);
 *
 *   // Register delivery callback on node 3
 *   Ptr<BpAgent> bpa3 = nodes.Get(3)->GetApplication(0)->GetObject<BpAgent>();
 *   bpa3->SetReceiveCallback(MakeCallback(&MyApp::OnBundleReceived, &myApp));
 */

#include "bp-bundle.h"
#include "bp-bundle-store.h"
#include "bp-cla.h"
#include "bp-routing-base.h"
#include "ns3/application.h"
#include "ns3/event-id.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ns3 {
namespace dtn {

class BpAgent : public Application
{
public:
    static TypeId GetTypeId();

    BpAgent();
    ~BpAgent() override;

    // ── Configuration (call before simulation start) ──────────────────────────

    /**
     * \brief Set this node's primary EID (used as bundle source).
     */
    void SetLocalEid(const EndpointId& eid);
    void SetLocalEid(const std::string& eid) { SetLocalEid(EndpointId(eid)); }
    const EndpointId& GetLocalEid() const { return m_localEid; }

    void SetLocalEidString(std::string eid) { SetLocalEid(EndpointId(eid)); }
    std::string GetLocalEidString() const { return m_localEid.GetUri(); }

    /**
     * \brief Attach a routing protocol (typically CgrAdapter).
     */
    void SetRoutingProtocol(Ptr<DtnRoutingBase> routing);

    /**
     * \brief Register a CLA. Multiple CLAs may be registered.
     * The CLA name ("udp", "tcp", "ltp") is used by the routing module
     * to select the appropriate CLA for each route.
     */
    void AddCla(Ptr<ConvergenceLayerAdapter> cla);

    /**
     * \brief Return the CLA with a given name, or nullptr.
     */
    Ptr<ConvergenceLayerAdapter> GetCla(const std::string& name) const;

    // ── Application interface ─────────────────────────────────────────────────

    /**
     * \brief Delivery callback: fired when a bundle arrives at this node's BPA.
     *
     * Parameters: (source EID, destination EID, payload packet)
     */
    using DeliverCallback = std::function<void(const EndpointId& src,
                                               const EndpointId& dst,
                                               Ptr<Packet>       payload)>;
    void SetReceiveCallback(DeliverCallback cb) { m_deliverCb = cb; }

    // ── Bundle transmission API (called by applications) ──────────────────────

    /**
     * \brief Transmit a bundle to a destination endpoint.
     *
     * \param destEid    Destination endpoint ID.
     * \param payload    Application data.
     * \param lifetime   Bundle lifetime in seconds (default 3600).
     * \param custodyReq Request custody transfer.
     * \return           Identity key of the created bundle.
     */
    std::string SendBundle(const EndpointId& destEid,
                           Ptr<Packet>       payload,
                           uint64_t          lifetime    = 3600,
                           bool              custodyReq  = false);

    std::string SendBundle(const std::string& destEid,
                           Ptr<Packet>        payload,
                           uint64_t           lifetime   = 3600,
                           bool               custodyReq = false)
    { return SendBundle(EndpointId(destEid), payload, lifetime, custodyReq); }

    // ── Statistics ────────────────────────────────────────────────────────────
    uint64_t GetBundlesSent()      const { return m_statSent; }
    uint64_t GetBundlesReceived()  const { return m_statReceived; }
    uint64_t GetBundlesDelivered() const { return m_statDelivered; }
    uint64_t GetBundlesExpired()   const { return m_statExpired; }
    uint64_t GetBundlesDropped()   const { return m_statDropped; }

    const BundleStore& GetStore() const { return m_store; }

protected:
    // ── ns3::Application lifecycle ────────────────────────────────────────────
    void StartApplication() override;
    void StopApplication()  override;

private:
    // ── RFC 5050 §5 procedures ────────────────────────────────────────────────
    void DoDispatch(BundlePtr bundle);          // §5.3
    void DoForward(BundlePtr bundle);           // §5.4
    void DoLocalDeliver(BundlePtr bundle);      // §5.7
    void DoDelete(BundlePtr bundle,             // §5.13
                  uint8_t reasonCode);
    void DoDiscard(BundlePtr bundle);           // §5.14

    // ── RFC 5050 §6 administrative records ────────────────────────────────────
    void GenerateCustodySignal(BundlePtr bundle,
                               bool        success,
                               uint8_t     reasonCode);

    // ── CLA callback handlers ─────────────────────────────────────────────────
    void OnBundleReceived(BundlePtr bundle);
    void OnSendComplete(BundlePtr bundle, bool success);

    // ── Expiry sweep ──────────────────────────────────────────────────────────
    void ScheduleExpirySweep();
    void DoExpirySweep();

    // ── Timestamp management ──────────────────────────────────────────────────
    uint64_t GetDtnNow() const;   ///< Current time in DTN epoch seconds
    uint64_t NextSeqNo();         ///< Monotonically increasing sequence number

    // ── Members ───────────────────────────────────────────────────────────────
    EndpointId                m_localEid;
    Ptr<DtnRoutingBase>       m_routing;
    BundleStore               m_store;
    DeliverCallback           m_deliverCb;

    std::map<std::string, Ptr<ConvergenceLayerAdapter>> m_clas;  // name → CLA

    EventId                   m_expirySweepEvent;
    Time                      m_expirySweepInterval;

    uint64_t                  m_seqNo           {0};
    static constexpr uint64_t DTN_EPOCH_OFFSET  {0}; // Set to real epoch diff if needed

    // Statistics
    uint64_t m_statSent      {0};
    uint64_t m_statReceived  {0};
    uint64_t m_statDelivered {0};
    uint64_t m_statExpired   {0};
    uint64_t m_statDropped   {0};

    // Reason codes (RFC 5050 Figure 12)
    static constexpr uint8_t RC_NO_INFO             = 0x00;
    static constexpr uint8_t RC_LIFETIME_EXPIRED    = 0x01;
    static constexpr uint8_t RC_FWD_UNIDIRECTIONAL  = 0x02;
    static constexpr uint8_t RC_TX_CANCELLED        = 0x03;
    static constexpr uint8_t RC_DEPLETED_STORAGE    = 0x04;
    static constexpr uint8_t RC_DEST_UNINTELLIGIBLE = 0x05;
    static constexpr uint8_t RC_NO_ROUTE            = 0x06;
    static constexpr uint8_t RC_NO_TIMELY_CONTACT   = 0x07;
    static constexpr uint8_t RC_BLOCK_UNINTELLIGIBLE= 0x08;
};

} // namespace dtn
} // namespace ns3

#endif // BP_AGENT_H
