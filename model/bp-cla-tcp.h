#ifndef BP_CLA_TCP_H
#define BP_CLA_TCP_H

/**
 * \file bp-cla-tcp.h
 * \brief TCP Convergence Layer Adapter.
 *
 * Each bundle transmission opens a TCP connection to the peer, sends the
 * bundle, and closes the connection (simple, connection-per-bundle mode).
 *
 * A more production-like implementation would maintain persistent connections
 * and multiplex bundles over them, but for DTN simulations where contacts
 * are intermittent, per-bundle connections are a reasonable default.
 *
 * Wire framing: 4-byte little-endian length prefix followed by the bundle
 * bytes (same as UdpCla format, enabling shared deserialization logic).
 *
 * Default port: 4556.
 */

#include "bp-cla.h"
#include "ns3/socket.h"
#include "ns3/inet-socket-address.h"
#include <map>
#include <vector>
#include <string>

namespace ns3 {
namespace dtn {

class TcpCla : public ConvergenceLayerAdapter
{
public:
    static TypeId GetTypeId();

    TcpCla();
    ~TcpCla() override = default;

    void SetPort(uint16_t port) { m_port = port; }
    uint16_t GetPort()    const { return m_port; }

    void AddNeighbour(const EndpointId& eid, const Ipv4Address& addr);
    void AddNeighbour(const std::string& eid, const Ipv4Address& addr)
    { AddNeighbour(EndpointId(eid), addr); }

    // ── ConvergenceLayerAdapter interface ─────────────────────────────────────
    void        SetNode(Ptr<Node> node) override;
    void        SendBundle(BundlePtr bundle, const EndpointId& nextHopEid) override;
    void        StartListening() override;
    void        Stop() override;
    std::string GetClaName() const override { return "tcp"; }

private:
    // Server-side callbacks
    bool HandleConnectionRequest(Ptr<Socket> socket, const Address& from);
    void HandleAccept(Ptr<Socket> socket, const Address& from);
    void HandleReceive(Ptr<Socket> socket);

    // Per-connection receive buffer (for reassembling partial reads)
    struct RxState
    {
        std::vector<uint8_t> buffer;
        uint32_t             expectedLen {0};
        bool                 gotLen      {false};
    };

    static std::vector<uint8_t> SerializeBundle(BundlePtr bundle);
    static BundlePtr          DeserializeBundle(const uint8_t* data, uint32_t len);

    uint16_t                          m_port     {4556};
    Ptr<Socket>                       m_listenSocket;
    std::map<EndpointId, Ipv4Address> m_neighbourTable;
    std::map<Ptr<Socket>, RxState>    m_rxState;
};

} // namespace dtn
} // namespace ns3

#endif // BP_CLA_TCP_H
