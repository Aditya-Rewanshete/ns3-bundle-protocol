/**
 * \file bp-mixed-cla.cc
 * \brief Complex Example: Heterogeneous Convergence Layers (TCP and UDP)
 *
 * DTN nodes often act as gateways between fundamentally different networks.
 * This script demonstrates how the ns-3 Bundle Protocol Agent (`BpAgent`)
 * multiplexes multiple Convergence Layer Adapters (CLAs).
 * 
 * Topology:
 * [UDP Edge Node 0] <--(UDP)--> [DTN Gateway 1] <--(TCP)--> [TCP Edge Node 2]
 *
 * Features Demonstrated:
 * 1. Attaching `UdpCla` AND `TcpCla` to the same `BpAgent`.
 * 2. Cross-CLA bundle forwarding. The bundle is serialized over UDP, reconstructed
 *    in the gateway `BundleStore`, and then re-serialized over TCP streams.
 * 3. Asymmetric link configuration.
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/csma-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/bundle-protocol-module.h"

using namespace ns3;
using namespace ns3::dtn;

NS_LOG_COMPONENT_DEFINE("BpMixedClaExample");

int 
main(int argc, char *argv[])
{
    LogComponentEnable("BpAgent", LOG_LEVEL_INFO);
    LogComponentEnable("BpClaUdp", LOG_LEVEL_INFO);
    LogComponentEnable("BpClaTcp", LOG_LEVEL_INFO);
    LogComponentEnable("BpMixedClaExample", LOG_LEVEL_INFO);

    // 1. Create the 3 nodes
    NodeContainer nodes;
    nodes.Create(3); // 0=UDP Edge, 1=Gateway, 2=TCP Edge

    InternetStackHelper internet;
    internet.Install(nodes);

    // 2. Setup UDP Subnet (Node 0 <-> Node 1) using CSMA (Ethernet model)
    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("100Mbps"));
    csma.SetChannelAttribute("Delay", TimeValue(NanoSeconds(6560))); // LAN delay
    NetDeviceContainer udpSubnet = csma.Install(NodeContainer(nodes.Get(0), nodes.Get(1)));
    
    Ipv4AddressHelper ipv4Udp;
    ipv4Udp.SetBase("192.168.1.0", "255.255.255.0");
    Ipv4InterfaceContainer iUdp = ipv4Udp.Assign(udpSubnet);

    // 3. Setup TCP Subnet (Node 1 <-> Node 2) using PointToPoint (WAN model)
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("50ms")); // WAN delay
    NetDeviceContainer tcpSubnet = p2p.Install(NodeContainer(nodes.Get(1), nodes.Get(2)));

    Ipv4AddressHelper ipv4Tcp;
    ipv4Tcp.SetBase("10.0.0.0", "255.255.255.0");
    Ipv4InterfaceContainer iTcp = ipv4Tcp.Assign(tcpSubnet);

    // 4. Configure BP Agents
    Ptr<BpAgent> bp0 = CreateObject<BpAgent>();
    bp0->SetLocalEid("dtn://edge-udp/app");
    Ptr<CgrAdapter> r0 = CreateObject<CgrAdapter>();
    r0->SetDefaultClaName("udp");
    bp0->SetRoutingProtocol(r0);

    Ptr<BpAgent> bp1 = CreateObject<BpAgent>(); // Gateway
    bp1->SetLocalEid("dtn://gateway/app");
    Ptr<CgrAdapter> r1 = CreateObject<CgrAdapter>();
    r1->SetDefaultClaName("tcp"); // Gateway forwards out via TCP
    bp1->SetRoutingProtocol(r1);

    Ptr<BpAgent> bp2 = CreateObject<BpAgent>();
    bp2->SetLocalEid("dtn://edge-tcp/app");
    Ptr<CgrAdapter> r2 = CreateObject<CgrAdapter>();
    r2->SetDefaultClaName("tcp");
    bp2->SetRoutingProtocol(r2);

    for (auto r : {r0, r1, r2}) {
        r->RegisterNodeEid(0, "dtn://edge-udp/app");
        r->RegisterNodeEid(1, "dtn://gateway/app");
        r->RegisterNodeEid(2, "dtn://edge-tcp/app");
    }

    // == Attach UDP CLA to Node 0 ==
    Ptr<UdpCla> udp0 = CreateObject<UdpCla>();
    udp0->SetPort(4556);
    udp0->AddNeighbour("dtn://edge-tcp/app", iUdp.GetAddress(1)); // Send to gateway IP
    bp0->AddCla(udp0);

    // == Attach UDP AND TCP CLAs to Node 1 (Gateway) ==
    Ptr<UdpCla> udp1 = CreateObject<UdpCla>();
    udp1->SetPort(4556);
    udp1->AddNeighbour("dtn://edge-udp/app", iUdp.GetAddress(0)); // Return Path
    bp1->AddCla(udp1);

    Ptr<TcpCla> tcp1 = CreateObject<TcpCla>();
    tcp1->SetPort(4556);
    tcp1->AddNeighbour("dtn://edge-tcp/app", iTcp.GetAddress(1)); // Forward Path
    bp1->AddCla(tcp1);

    // == Attach TCP CLA to Node 2 ==
    Ptr<TcpCla> tcp2 = CreateObject<TcpCla>();
    tcp2->SetPort(4556);
    tcp2->AddNeighbour("dtn://gateway/app", iTcp.GetAddress(0)); // Return path
    bp2->AddCla(tcp2);

    // 5. Install Applications
    nodes.Get(0)->AddApplication(bp0); bp0->SetStartTime(Seconds(0.0));
    nodes.Get(1)->AddApplication(bp1); bp1->SetStartTime(Seconds(0.0));
    nodes.Get(2)->AddApplication(bp2); bp2->SetStartTime(Seconds(0.0));

    // 6. Generate Mixed Traffic at T=2.0s
    Simulator::Schedule(Seconds(2.0),
        [bp0]() {
            NS_LOG_INFO(Simulator::Now().GetSeconds() << "s: UDP Edge generating bundle -> TCP Edge...");
            Ptr<Packet> p = Create<Packet>(1500); // 1.5 KB payload
            bp0->SendBundle(EndpointId("dtn://edge-tcp/app"), p, 3600, false);
        });

    // 7. Receive Callback on TCP Edge
    bp2->SetReceiveCallback(
        [](const EndpointId& src, const EndpointId& dst, Ptr<Packet> buf) {
            NS_LOG_INFO(">>> " << Simulator::Now().GetSeconds() 
                        << "s: SUCCESS! TCP Edge received bundle from " << src << " <<<");
        });

    // 8. Run simulation
    Simulator::Stop(Seconds(10.0));
    Simulator::Run();
    Simulator::Destroy();

    return 0;
}
