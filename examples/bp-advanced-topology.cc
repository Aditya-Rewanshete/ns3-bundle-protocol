/**
 * \file bp-advanced-topology.cc
 * \brief Complex Example: Multi-hop Deep Space DTN Routing
 *
 * This example demonstrates a 4-node linear topology designed to simulate
 * interplanetary Delay-Tolerant Networking (DTN).
 * 
 * Topology:
 * [Earth Node 0] <--(1 sec delay)--> [Mars Relay 1] <--(1 sec delay)--> 
 * [Jupiter Relay 2] <--(1 sec delay)--> [Europa Lander 3]
 *
 * Features Demonstrated:
 * 1. Multi-hop bundle forwarding via the `BpAgent` and `CgrAdapter`.
 * 2. Simulating massive propagation delays using `PointToPointHelper`.
 * 3. Utilizing the core `BundleStore` to queue bundles while they await transmission.
 * 4. Tracking End-to-End latency.
 *
 * What to expect:
 * You should see Node 0 dispatch a bundle, Node 1 receive and immediately
 * forward it, Node 2 receive and forward it to Node 3. The total simulation
 * time for delivery should perfectly reflect the sum of the link delays.
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/bundle-protocol-module.h"

using namespace ns3;
using namespace ns3::dtn;

NS_LOG_COMPONENT_DEFINE("BpAdvancedTopologyExample");

// Utility function to wire up a pair of nodes with the BP Agent and UDP CLA
void 
ConfigureBpNode(Ptr<Node> node, std::string eidStr, uint16_t udpPort,
                Ptr<BpAgent>& agentOut, Ptr<UdpCla>& claOut, Ptr<CgrAdapter>& routerOut)
{
    agentOut = CreateObject<BpAgent>();
    agentOut->SetLocalEid(eidStr);

    routerOut = CreateObject<CgrAdapter>();
    routerOut->SetDefaultClaName("udp");
    agentOut->SetRoutingProtocol(routerOut);

    claOut = CreateObject<UdpCla>();
    claOut->SetPort(udpPort);
    agentOut->AddCla(claOut);

    node->AddApplication(agentOut);
    agentOut->SetStartTime(Seconds(0.0));
    agentOut->SetStopTime(Seconds(100.0));
}

int 
main(int argc, char *argv[])
{
    LogComponentEnable("BpAgent", LOG_LEVEL_INFO);
    LogComponentEnable("BpClaUdp", LOG_LEVEL_INFO);
    LogComponentEnable("BpAdvancedTopologyExample", LOG_LEVEL_INFO);

    // 1. Create 4 Nodes
    NodeContainer nodes;
    nodes.Create(4);

    // 2. Install IPv4 Stacks
    InternetStackHelper internet;
    internet.Install(nodes);

    // 3. Create High-Delay Point-To-Point Links
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("1Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("1000ms")); // 1 second propagation!

    NetDeviceContainer d0d1 = p2p.Install(nodes.Get(0), nodes.Get(1));
    NetDeviceContainer d1d2 = p2p.Install(nodes.Get(1), nodes.Get(2));
    NetDeviceContainer d2d3 = p2p.Install(nodes.Get(2), nodes.Get(3));

    // 4. Assign IP Addresses
    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer i0i1 = ipv4.Assign(d0d1);
    
    ipv4.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer i1i2 = ipv4.Assign(d1d2);

    ipv4.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer i2i3 = ipv4.Assign(d2d3);

    // 5. Setup Bundle Protocol Agents
    Ptr<BpAgent> bp0, bp1, bp2, bp3;
    Ptr<UdpCla> cla0, cla1, cla2, cla3;
    Ptr<CgrAdapter> r0, r1, r2, r3;

    ConfigureBpNode(nodes.Get(0), "dtn://earth/app",  4556, bp0, cla0, r0);
    ConfigureBpNode(nodes.Get(1), "dtn://mars/app",   4556, bp1, cla1, r1);
    ConfigureBpNode(nodes.Get(2), "dtn://jup/app",    4556, bp2, cla2, r2);
    ConfigureBpNode(nodes.Get(3), "dtn://europa/app", 4556, bp3, cla3, r3);

    // Provide EID -> Node mapping for the CGR stubs to know destination targets
    for (auto r : {r0, r1, r2, r3}) {
        r->RegisterNodeEid(0, "dtn://earth/app");
        r->RegisterNodeEid(1, "dtn://mars/app");
        r->RegisterNodeEid(2, "dtn://jup/app");
        r->RegisterNodeEid(3, "dtn://europa/app");
    }

    // 6. Hardcode Routing/CLA Neighbor Maps
    // In a real CGR implementation, this would be computed by Dijkstra's algorithm.
    // Here we explicitly tell the CLAs the IP address of the next hop EID.
    
    // Node 0 needs to reach Node 1
    cla0->AddNeighbour("dtn://mars/app", i0i1.GetAddress(1));
    // Since we use the CGR stub (which checks if the final destination is a neighbour),
    // we also map the final destination to the next hop IP for the CLA.
    cla0->AddNeighbour("dtn://europa/app", i0i1.GetAddress(1)); 

    // Node 1 receives from Node 0, forwards to Node 2
    cla1->AddNeighbour("dtn://earth/app", i0i1.GetAddress(0)); // Return path
    cla1->AddNeighbour("dtn://jup/app", i1i2.GetAddress(1));
    cla1->AddNeighbour("dtn://europa/app", i1i2.GetAddress(1)); // Proxy map

    // Node 2 receives from Node 1, forwards to Node 3
    cla2->AddNeighbour("dtn://mars/app", i1i2.GetAddress(0)); // Return path
    cla2->AddNeighbour("dtn://europa/app", i2i3.GetAddress(1));

    // 7. Inject a Bundle from Earth at T=5.0s
    Simulator::Schedule(Seconds(5.0),
        [bp0]() {
            NS_LOG_INFO("========================================================");
            NS_LOG_INFO(Simulator::Now().GetSeconds() << "s: EARTH generating transmission to EUROPA...");
            
            // 500 byte payload
            Ptr<Packet> payload = Create<Packet>(500); 
            
            // Lifetime = 86400 (1 day), Custody = false
            bp0->SendBundle(EndpointId("dtn://europa/app"), payload, 86400, false);
        });

    // 8. Setup Callback on Final Destination (Europa)
    bp3->SetReceiveCallback(
        [](const EndpointId& src, const EndpointId& dst, Ptr<Packet> payload) {
            NS_LOG_INFO("========================================================");
            NS_LOG_INFO(Simulator::Now().GetSeconds() << "s: EUROPA successfully received and decoded bundle!");
            NS_LOG_INFO("Source: " << src.GetUri() << " | Size: " << payload->GetSize() << " bytes");
            NS_LOG_INFO("Total End-to-End Latency: " << (Simulator::Now().GetSeconds() - 5.0) << " seconds.");
            NS_LOG_INFO("========================================================");
        });

    // 9. Run the simulation
    Simulator::Run();
    Simulator::Destroy();

    return 0;
}
