#include "bp-cla-ltp.h"
#include "bp-cla-udp.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include <memory>
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpClaLtp");
NS_OBJECT_ENSURE_REGISTERED(LtpCla);

TypeId
LtpCla::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::LtpCla")
        .SetParent<ConvergenceLayerAdapter>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<LtpCla>();
    return tid;
}

LtpCla::LtpCla() = default;

void
LtpCla::SetNode(Ptr<Node> node)
{
    ConvergenceLayerAdapter::SetNode(node);
}

void
LtpCla::SetLtpService(std::shared_ptr<LtpServiceInterface> svc)
{
    m_ltpService = svc;
    m_stubMode   = false;
    m_ltpService->SetReceiveCallback(
        [this](const uint8_t* data, uint32_t len)
        { OnLtpDataReceived(data, len); });
    NS_LOG_INFO("LtpCla: real LTP service registered");
}

void
LtpCla::AddNeighbour(const EndpointId& eid, uint64_t ltpEngineId)
{
    m_engineIdTable[eid] = ltpEngineId;
    NS_LOG_DEBUG("LtpCla: neighbour " << eid << " -> engineId=" << ltpEngineId);
}

// ── StartListening ────────────────────────────────────────────────────────────

void
LtpCla::StartListening()
{
    if (m_stubMode)
    {
        NS_LOG_WARN("LtpCla: running in STUB mode (no real LTP service). "
                    "Call SetLtpService() to attach a real LTP implementation.");
        return;
    }
    m_ltpService->Start();
    NS_LOG_INFO("LtpCla: LTP service started, localEngineId=" << m_localEngineId);
}

void
LtpCla::Stop()
{
    if (!m_stubMode && m_ltpService) m_ltpService->Stop();
}

// ── SendBundle ────────────────────────────────────────────────────────────────

void
LtpCla::SendBundle(BundlePtr bundle, const EndpointId& nextHopEid)
{
    auto raw = UdpCla::SerializeBundle(bundle);

    if (m_stubMode)
    {
        // In stub mode, deliver the bundle back to this node's BPA
        // with a tiny simulated delay (models zero-propagation-delay test).
        NS_LOG_WARN("LtpCla STUB: looping back bundle " << bundle->GetIdentityKey());
        Simulator::Schedule(MilliSeconds(1),
            [this, raw, bundle]()
            {
                BundlePtr rx = UdpCla::DeserializeBundle(raw.data(), raw.size());
                if (rx) NotifyBundleReceived(rx);
                NotifySendComplete(bundle, true);
            });
        return;
    }

    // Real LTP path
    auto it = m_engineIdTable.find(nextHopEid);
    if (it == m_engineIdTable.end())
    {
        NS_LOG_WARN("LtpCla: no engine ID for EID " << nextHopEid);
        NotifySendComplete(bundle, false);
        return;
    }

    uint64_t engineId = it->second;
    m_ltpService->Send(
        engineId, raw.data(), static_cast<uint32_t>(raw.size()),
        [this, bundle](bool ok)
        {
            NS_LOG_DEBUG("LtpCla: send complete for " << bundle->GetIdentityKey()
                         << " success=" << ok);
            NotifySendComplete(bundle, ok);
        });
}

// ── Receive ───────────────────────────────────────────────────────────────────

void
LtpCla::OnLtpDataReceived(const uint8_t* data, uint32_t len)
{
    BundlePtr bundle = UdpCla::DeserializeBundle(data, len);
    if (!bundle)
    {
        NS_LOG_WARN("LtpCla: failed to deserialize incoming bundle");
        return;
    }
    NS_LOG_INFO("LtpCla: received bundle " << bundle->GetIdentityKey());
    NotifyBundleReceived(bundle);
}

} // namespace dtn
} // namespace ns3
