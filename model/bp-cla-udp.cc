#include "bp-cla-udp.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/inet-socket-address.h"
#include "ns3/simulator.h"
#include "ns3/packet.h"
#include "ns3/socket.h"
#include "ns3/buffer.h"
#include "ns3/callback.h"
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpClaUdp");
NS_OBJECT_ENSURE_REGISTERED(UdpCla);

TypeId
UdpCla::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::UdpCla")
        .SetParent<ConvergenceLayerAdapter>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<UdpCla>()
        .AddAttribute("Port",
                      "UDP port for bundle reception",
                      UintegerValue(4556),
                      MakeUintegerAccessor(&UdpCla::m_port),
                      MakeUintegerChecker<uint16_t>());
    return tid;
}

UdpCla::UdpCla() = default;

void
UdpCla::SetNode(Ptr<Node> node)
{
    ConvergenceLayerAdapter::SetNode(node);
}

void
UdpCla::AddNeighbour(const EndpointId& eid, const Ipv4Address& addr)
{
    m_neighbourTable[eid] = addr;
    NS_LOG_DEBUG("UdpCla: neighbour " << eid << " -> " << addr);
}

void
UdpCla::StartListening()
{
    NS_ASSERT_MSG(m_node, "UdpCla::StartListening: node not set");

    m_rxSocket = Socket::CreateSocket(m_node,
                     TypeId::LookupByName("ns3::UdpSocketFactory"));
    InetSocketAddress local(Ipv4Address::GetAny(), m_port);
    if (m_rxSocket->Bind(local) != 0)
    {
        NS_FATAL_ERROR("UdpCla: failed to bind to port " << m_port);
    }
    m_rxSocket->SetRecvCallback(MakeCallback(&UdpCla::HandleReceive, this));
    NS_LOG_INFO("UdpCla: listening on port " << m_port);
}

void
UdpCla::Stop()
{
    if (m_rxSocket)
    {
        m_rxSocket->Close();
        m_rxSocket = nullptr;
    }
}

// ── Send ─────────────────────────────────────────────────────────────────────

void
UdpCla::SendBundle(BundlePtr bundle, const EndpointId& nextHopEid)
{
    auto it = m_neighbourTable.find(nextHopEid);
    if (it == m_neighbourTable.end())
    {
        NS_LOG_WARN("UdpCla: no neighbour entry for EID " << nextHopEid);
        NotifySendComplete(bundle, false);
        return;
    }

    Ipv4Address destAddr = it->second;
    auto raw = SerializeBundle(bundle);

    Ptr<Socket> txSocket = Socket::CreateSocket(m_node,
                               TypeId::LookupByName("ns3::UdpSocketFactory"));
    InetSocketAddress dest(destAddr, m_port);
    txSocket->Connect(dest);

    Ptr<Packet> pkt = Create<Packet>(raw.data(), raw.size());
    int sent = txSocket->Send(pkt);
    txSocket->Close();

    if (sent < 0)
    {
        NS_LOG_WARN("UdpCla: send failed to " << destAddr);
        NotifySendComplete(bundle, false);
    }
    else
    {
        NS_LOG_INFO("UdpCla: sent " << sent << " bytes to " << destAddr
                    << " for bundle " << bundle->GetIdentityKey());
        NotifySendComplete(bundle, true);
    }
}

// ── Receive ───────────────────────────────────────────────────────────────────

void
UdpCla::HandleReceive(Ptr<Socket> socket)
{
    Ptr<Packet> pkt;
    Address from;
    while ((pkt = socket->RecvFrom(from)))
    {
        uint32_t size = pkt->GetSize();
        std::vector<uint8_t> buf(size);
        pkt->CopyData(buf.data(), size);

        BundlePtr bundle = DeserializeBundle(buf.data(), size);
        if (!bundle)
        {
            NS_LOG_WARN("UdpCla: failed to deserialize incoming bundle");
            continue;
        }
        NS_LOG_INFO("UdpCla: received bundle " << bundle->GetIdentityKey()
                    << " from " << InetSocketAddress::ConvertFrom(from).GetIpv4());
        NotifyBundleReceived(bundle);
    }
}

// ── Serialization ─────────────────────────────────────────────────────────────
//
// Wire format (simple):
//   [4 bytes: primary header size LE] [primary header bytes]
//   [4 bytes: payload size LE]        [payload bytes]
//
// A production implementation would follow RFC 5050 canonical block
// structure with block type codes. This format is sufficient for
// simulation purposes.

std::vector<uint8_t>
UdpCla::SerializeBundle(BundlePtr bundle)
{
    // Serialize the primary header into a temporary ns3::Buffer
    BpHeader& hdr = bundle->GetPrimaryHeader();
    uint32_t hdrSize = hdr.GetSerializedSize();
    Buffer hdrBuf;
    hdrBuf.AddAtStart(hdrSize);
    hdr.Serialize(hdrBuf.Begin());

    uint32_t payloadSize = bundle->GetPayloadSize();
    Ptr<Packet> payload = bundle->GetPayload();

    std::vector<uint8_t> raw;
    raw.reserve(4 + hdrSize + 4 + payloadSize);

    // Header size (little-endian 4 bytes)
    raw.push_back(hdrSize & 0xFF);
    raw.push_back((hdrSize >> 8)  & 0xFF);
    raw.push_back((hdrSize >> 16) & 0xFF);
    raw.push_back((hdrSize >> 24) & 0xFF);

    // Header bytes
    Buffer::Iterator it = hdrBuf.Begin();
    for (uint32_t i = 0; i < hdrSize; i++) raw.push_back(it.ReadU8());

    // Payload size
    raw.push_back(payloadSize & 0xFF);
    raw.push_back((payloadSize >> 8)  & 0xFF);
    raw.push_back((payloadSize >> 16) & 0xFF);
    raw.push_back((payloadSize >> 24) & 0xFF);

    // Payload bytes
    if (payloadSize > 0)
    {
        std::vector<uint8_t> pd(payloadSize);
        payload->CopyData(pd.data(), payloadSize);
        raw.insert(raw.end(), pd.begin(), pd.end());
    }

    return raw;
}

BundlePtr
UdpCla::DeserializeBundle(const uint8_t* data, uint32_t len)
{
    if (len < 8) return nullptr;

    uint32_t hdrSize = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    if (4 + hdrSize + 4 > len) return nullptr;

    // Deserialize primary header
    Buffer hdrBuf;
    hdrBuf.AddAtStart(hdrSize);
    Buffer::Iterator wit = hdrBuf.Begin();
    for (uint32_t i = 0; i < hdrSize; i++) wit.WriteU8(data[4 + i]);

    auto bundle = MakeBundle();
    Buffer::Iterator rit = hdrBuf.Begin();
    bundle->GetPrimaryHeader().Deserialize(rit);

    // Payload
    uint32_t payOffset = 4 + hdrSize;
    uint32_t payloadSize = data[payOffset]     | (data[payOffset+1] << 8)
                         | (data[payOffset+2] << 16) | (data[payOffset+3] << 24);
    if (payOffset + 4 + payloadSize > len) return nullptr;

    Ptr<Packet> payload = Create<Packet>(data + payOffset + 4, payloadSize);
    bundle->SetPayload(payload);

    return bundle;
}

} // namespace dtn
} // namespace ns3
