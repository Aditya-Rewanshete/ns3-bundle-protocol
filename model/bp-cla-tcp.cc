#include "bp-cla-tcp.h"
#include "bp-cla-udp.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/tcp-socket-factory.h"
#include "ns3/inet-socket-address.h"
#include "ns3/simulator.h"
#include "ns3/packet.h"
#include "ns3/socket.h"
#include "ns3/callback.h"
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpClaTcp");
NS_OBJECT_ENSURE_REGISTERED(TcpCla);

TypeId
TcpCla::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::TcpCla")
        .SetParent<ConvergenceLayerAdapter>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<TcpCla>()
        .AddAttribute("Port",
                      "TCP port for bundle reception",
                      UintegerValue(4556),
                      MakeUintegerAccessor(&TcpCla::m_port),
                      MakeUintegerChecker<uint16_t>());
    return tid;
}

TcpCla::TcpCla() = default;

void
TcpCla::SetNode(Ptr<Node> node)
{
    ConvergenceLayerAdapter::SetNode(node);
}

void
TcpCla::AddNeighbour(const EndpointId& eid, const Ipv4Address& addr)
{
    m_neighbourTable[eid] = addr;
    NS_LOG_DEBUG("TcpCla: neighbour " << eid << " -> " << addr);
}

// ── Listen ────────────────────────────────────────────────────────────────────

void
TcpCla::StartListening()
{
    NS_ASSERT_MSG(m_node, "TcpCla::StartListening: node not set");

    m_listenSocket = Socket::CreateSocket(m_node,
                         TypeId::LookupByName("ns3::TcpSocketFactory"));
    InetSocketAddress local(Ipv4Address::GetAny(), m_port);
    m_listenSocket->Bind(local);
    m_listenSocket->Listen();
    m_listenSocket->SetAcceptCallback(
        MakeCallback(&TcpCla::HandleConnectionRequest, this),
        MakeCallback(&TcpCla::HandleAccept, this));
    NS_LOG_INFO("TcpCla: listening on port " << m_port);
}

void
TcpCla::Stop()
{
    if (m_listenSocket)
    {
        m_listenSocket->Close();
        m_listenSocket = nullptr;
    }
    for (auto& [sock, _] : m_rxState) sock->Close();
    m_rxState.clear();
}

// ── Send ─────────────────────────────────────────────────────────────────────

void
TcpCla::SendBundle(BundlePtr bundle, const EndpointId& nextHopEid)
{
    auto it = m_neighbourTable.find(nextHopEid);
    if (it == m_neighbourTable.end())
    {
        NS_LOG_WARN("TcpCla: no neighbour entry for EID " << nextHopEid);
        NotifySendComplete(bundle, false);
        return;
    }

    Ipv4Address destAddr = it->second;
    auto raw = SerializeBundle(bundle);

    // Prepend 4-byte total length
    uint32_t totalLen = raw.size();
    std::vector<uint8_t> framed;
    framed.reserve(4 + totalLen);
    framed.push_back(totalLen & 0xFF);
    framed.push_back((totalLen >> 8)  & 0xFF);
    framed.push_back((totalLen >> 16) & 0xFF);
    framed.push_back((totalLen >> 24) & 0xFF);
    framed.insert(framed.end(), raw.begin(), raw.end());

    Ptr<Socket> txSocket = Socket::CreateSocket(m_node,
                               TypeId::LookupByName("ns3::TcpSocketFactory"));
    InetSocketAddress dest(destAddr, m_port);
    txSocket->Connect(dest);
    Ptr<Packet> pkt = Create<Packet>(framed.data(), framed.size());
    int sent = txSocket->Send(pkt);
    txSocket->Close();

    if (sent < 0)
    {
        NS_LOG_WARN("TcpCla: send failed to " << destAddr);
        NotifySendComplete(bundle, false);
    }
    else
    {
        NS_LOG_INFO("TcpCla: sent bundle " << bundle->GetIdentityKey()
                    << " (" << sent << " bytes) to " << destAddr);
        NotifySendComplete(bundle, true);
    }
}

// ── Server callbacks ──────────────────────────────────────────────────────────

bool
TcpCla::HandleConnectionRequest(Ptr<Socket>, const Address&)
{
    return true;  // accept all incoming connections
}

void
TcpCla::HandleAccept(Ptr<Socket> socket, const Address&)
{
    socket->SetRecvCallback(MakeCallback(&TcpCla::HandleReceive, this));
    m_rxState[socket] = RxState{};
}

void
TcpCla::HandleReceive(Ptr<Socket> socket)
{
    RxState& state = m_rxState[socket];
    Ptr<Packet> pkt;

    while ((pkt = socket->Recv()))
    {
        uint32_t sz = pkt->GetSize();
        std::vector<uint8_t> chunk(sz);
        pkt->CopyData(chunk.data(), sz);
        state.buffer.insert(state.buffer.end(), chunk.begin(), chunk.end());

        // Try to extract complete framed messages
        while (true)
        {
            if (!state.gotLen)
            {
                if (state.buffer.size() < 4) break;
                state.expectedLen =
                    state.buffer[0] | (state.buffer[1] << 8) |
                    (state.buffer[2] << 16) | (state.buffer[3] << 24);
                state.gotLen = true;
                state.buffer.erase(state.buffer.begin(), state.buffer.begin() + 4);
            }

            if (state.buffer.size() < state.expectedLen) break;

            BundlePtr bundle = DeserializeBundle(state.buffer.data(),
                                                   state.expectedLen);
            state.buffer.erase(state.buffer.begin(),
                                state.buffer.begin() + state.expectedLen);
            state.gotLen    = false;
            state.expectedLen = 0;

            if (bundle)
            {
                NS_LOG_INFO("TcpCla: received bundle " << bundle->GetIdentityKey());
                NotifyBundleReceived(bundle);
            }
            else
            {
                NS_LOG_WARN("TcpCla: failed to deserialize bundle");
            }
        }
    }
}

// ── Serialization (identical to UDP for portability) ─────────────────────────

std::vector<uint8_t>
TcpCla::SerializeBundle(BundlePtr bundle)
{
    return UdpCla::SerializeBundle(bundle);
}

BundlePtr
TcpCla::DeserializeBundle(const uint8_t* data, uint32_t len)
{
    return UdpCla::DeserializeBundle(data, len);
}

} // namespace dtn
} // namespace ns3
