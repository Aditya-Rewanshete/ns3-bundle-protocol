#ifndef BP_CLA_UDP_H
#define BP_CLA_UDP_H

/**
 * \file bp-cla-udp.h
 * \brief UDP Convergence Layer Adapter.
 *
 * Bundles are serialized into UDP datagrams. Each datagram carries
 * exactly one bundle (no fragmentation at the CLA level; BP-level
 * fragmentation is handled by the BPA before calling the CLA).
 *
 * EID-to-IP mapping: the EID SSP is assumed to be of the form
 * "//hostname_or_ip/..." and the CLA resolves the hostname portion.
 * For simulations it is simpler to register node IPs explicitly via
 * AddNeighbour().
 *
 * Default port: 4556 (IANA assigned for DTN UDP CL).
 */

#include "bp-cla.h"
#include "ns3/socket.h"
#include "ns3/inet-socket-address.h"
#include <map>
#include <vector>
#include <string>

namespace ns3 {
namespace dtn {

class UdpCla : public ConvergenceLayerAdapter
{
public:
    static TypeId GetTypeId();

    UdpCla();
    ~UdpCla() override = default;

    // ── Configuration ─────────────────────────────────────────────────────────
    void SetPort(uint16_t port)   { m_port = port; }
    uint16_t GetPort()      const { return m_port; }

    /**
     * \brief Register a next-hop EID → IP address mapping.
     *
     * The BPA calls this (or the helper populates it) so the CLA knows
     * which IP to use when sending to a given EID.
     */
    void AddNeighbour(const EndpointId& eid, const Ipv4Address& addr);
    void AddNeighbour(const std::string& eid, const Ipv4Address& addr)
    { AddNeighbour(EndpointId(eid), addr); }

    // ── ConvergenceLayerAdapter interface ─────────────────────────────────────
    void        SetNode(Ptr<Node> node) override;
    void        SendBundle(BundlePtr bundle, const EndpointId& nextHopEid) override;
    void        StartListening() override;
    void        Stop() override;
    std::string GetClaName() const override { return "udp"; }

    /**
     * \brief Serialize a bundle into a raw byte buffer.
     * Public so TcpCla and LtpCla can reuse the same wire format.
     */
    static std::vector<uint8_t> SerializeBundle(BundlePtr bundle);

    /**
     * \brief Reconstruct a bundle from a raw byte buffer.
     * Public so TcpCla and LtpCla can reuse the same wire format.
     */
    static BundlePtr DeserializeBundle(const uint8_t* data, uint32_t len);

private:
    void HandleReceive(Ptr<Socket> socket);

    uint16_t                           m_port    {4556};
    Ptr<Socket>                        m_rxSocket;
    std::map<EndpointId, Ipv4Address>  m_neighbourTable;
};

} // namespace dtn
} // namespace ns3

#endif // BP_CLA_UDP_H
