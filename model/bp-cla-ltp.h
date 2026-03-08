#ifndef BP_CLA_LTP_H
#define BP_CLA_LTP_H

/**
 * \file bp-cla-ltp.h
 * \brief LTP (Licklider Transmission Protocol) Convergence Layer Adapter.
 *
 * LTP (RFC 5326) is the preferred convergence layer for deep-space DTN
 * because it provides reliable segmented delivery over lossy links with
 * long propagation delays.
 *
 * This file provides:
 *  1. An abstract LtpServiceInterface that the LtpCla uses internally,
 *     so the BP module does NOT depend on a specific LTP implementation.
 *  2. LtpCla: the concrete CLA that delegates sends/receives to whatever
 *     LTP service is registered.
 *
 * To connect to a real LTP ns3 module, create a class that inherits
 * LtpServiceInterface and wrap your LTP module's API. Then call
 * LtpCla::SetLtpService(yourImpl) before starting the simulation.
 *
 * Until an LTP module is available, LtpCla operates in "loopback/stub"
 * mode: bundles are delivered to the local BPA immediately (zero delay).
 * This lets the rest of the BP stack be tested before LTP is ready.
 */

#include "bp-cla.h"
#include <functional>
#include <map>
#include <memory>

namespace ns3 {
namespace dtn {

// ── LTP service interface ────────────────────────────────────────────────────

/**
 * \class LtpServiceInterface
 * \brief Abstract interface to an LTP implementation.
 *
 * The LtpCla uses this interface so it remains decoupled from any
 * specific LTP ns3 module.
 */
class LtpServiceInterface
{
public:
    virtual ~LtpServiceInterface() = default;

    /**
     * \brief Called by LtpCla: transmit data to a remote LTP engine.
     *
     * \param engineId   Remote LTP engine ID (maps to a node in the simulation).
     * \param data       Raw bundle bytes.
     * \param len        Number of bytes.
     * \param onComplete Callback: (success) → void
     */
    virtual void Send(uint64_t engineId,
                      const uint8_t* data, uint32_t len,
                      std::function<void(bool)> onComplete) = 0;

    /**
     * \brief Called by LtpCla: register a callback for incoming data.
     *
     * When the LTP layer delivers a complete block, it calls this callback
     * with the raw bytes.
     */
    using DataCallback = std::function<void(const uint8_t* data, uint32_t len)>;
    virtual void SetReceiveCallback(DataCallback cb) = 0;

    /**
     * \brief Start/stop the LTP service.
     */
    virtual void Start() = 0;
    virtual void Stop()  = 0;
};

// ── LTP CLA ──────────────────────────────────────────────────────────────────

class LtpCla : public ConvergenceLayerAdapter
{
public:
    static TypeId GetTypeId();

    LtpCla();
    ~LtpCla() override = default;

    /**
     * \brief Register an LTP service implementation.
     *
     * If never called, the CLA operates in stub mode (instant local delivery).
     */
    void SetLtpService(std::shared_ptr<LtpServiceInterface> svc);

    /**
     * \brief Map a next-hop EID to an LTP engine ID.
     *
     * LTP identifies peers by 64-bit engine IDs rather than IP addresses.
     * This mapping must be populated before the simulation starts.
     */
    void AddNeighbour(const EndpointId& eid, uint64_t ltpEngineId);
    void AddNeighbour(const std::string& eid, uint64_t ltpEngineId)
    { AddNeighbour(EndpointId(eid), ltpEngineId); }

    /**
     * \brief Set this node's own LTP engine ID.
     */
    void SetLocalEngineId(uint64_t id) { m_localEngineId = id; }

    // ── ConvergenceLayerAdapter interface ─────────────────────────────────────
    void        SetNode(Ptr<Node> node) override;
    void        SendBundle(BundlePtr bundle, const EndpointId& nextHopEid) override;
    void        StartListening() override;
    void        Stop() override;
    std::string GetClaName() const override { return "ltp"; }

private:
    void OnLtpDataReceived(const uint8_t* data, uint32_t len);

    std::shared_ptr<LtpServiceInterface>   m_ltpService;
    std::map<EndpointId, uint64_t>         m_engineIdTable;
    uint64_t                               m_localEngineId {0};
    bool                                   m_stubMode      {true};
};

} // namespace dtn
} // namespace ns3

#endif // BP_CLA_LTP_H
