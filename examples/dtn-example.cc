/**
 * \file dtn-example.cc
 * \brief Example DTN simulation using the Bundle Protocol module + CGR.
 *
 * Topology:  node0 ──── node1 ──── node2
 *
 * node0 sends a bundle to node2. With CGR, node0 routes via node1.
 * This example uses UDP CLAs and the CgrAdapter stub.
 *
 * To run:
 *   ./ns3 run scratch/dtn-example
 *
 * To enable logging:
 *   NS_LOG="BpAgent:BpClaUdp:BpCgrAdapter" ./ns3 run scratch/dtn-example
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"

// Bundle Protocol module
#include "bundle-protocol/helper/bp-helper.h"
#include "bundle-protocol/model/bp-cgr-adapter.h"

using namespace ns3;
using namespace ns3::dtn;

// ── Delivery callback ─────────────────────────────────────────────────────────

void
OnBundleDelivered(const EndpointId& src, const EndpointId& dst, Ptr<Packet> payload)
{
    std::cout << Simulator::Now().GetSeconds() << "s  DELIVERED"
              << " src=" << src
              << " dst=" << dst
              << " bytes=" << payload->GetSize()
              << std::endl;
}

// ── main ──────────────────────────────────────────────────────────────────────

int
main(int argc, char* argv[])
{
    // Logging
    LogComponentEnable("BpAgent",      LOG_LEVEL_INFO);
    LogComponentEnable("BpClaUdp",     LOG_LEVEL_INFO);
    LogComponentEnable("BpCgrAdapter", LOG_LEVEL_DEBUG);

    // ── Topology ──────────────────────────────────────────────────────────────
    NodeContainer nodes;
    nodes.Create(3);

    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("10Mbps"));
    p2p.SetChannelAttribute("Delay",   StringValue("10ms"));

    NetDeviceContainer dev01 = p2p.Install(nodes.Get(0), nodes.Get(1));
    NetDeviceContainer dev12 = p2p.Install(nodes.Get(1), nodes.Get(2));

    InternetStackHelper internet;
    internet.Install(nodes);

    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.0.0.0", "255.255.255.0");
    Ipv4InterfaceContainer iface01 = ipv4.Assign(dev01);

    ipv4.SetBase("10.0.1.0", "255.255.255.0");
    Ipv4InterfaceContainer iface12 = ipv4.Assign(dev12);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    // ── Bundle Protocol setup ─────────────────────────────────────────────────

    // EID map: node index → EID
    std::map<uint32_t, std::string> eids = {
        {0, "dtn://node0/"},
        {1, "dtn://node1/"},
        {2, "dtn://node2/"},
    };

    // Create CGR adapter and register EIDs
    auto cgr = CreateObject<CgrAdapter>();
    cgr->SetDefaultClaName("udp");
    for (auto& [id, eid] : eids)
        cgr->RegisterNodeEid(id, eid);

    // ── TODO: wire in your real CGR engine here ───────────────────────────────
    //
    //   Ptr<YourCgrEngine> cgrEngine = CreateObject<YourCgrEngine>();
    //   cgrEngine->LoadContactPlan("contacts.json");
    //   cgr->SetCgrEngine(cgrEngine);
    //
    // ─────────────────────────────────────────────────────────────────────────

    // Install BpAgents
    BpHelper bpHelper;
    bpHelper.SetRoutingProtocol(cgr);
    for (auto& [id, eid] : eids)
        bpHelper.SetNodeEid(id, eid);

    ApplicationContainer bpApps = bpHelper.Install(nodes);

    // ── Add UDP CLAs ──────────────────────────────────────────────────────────
    //
    // Node 0: can reach node 1 via iface01
    // Node 1: can reach node 0 and node 2
    // Node 2: can reach node 1 via iface12
    //
    // We build per-node CLA configs manually here since nodes
    // are not all on the same subnet.

    {
        // Node 0 UDP CLA
        Ptr<UdpCla> cla0 = CreateObject<UdpCla>();
        cla0->AddNeighbour("dtn://node1/", iface01.GetAddress(1)); // node1's IP on subnet 01
        BpHelper::GetBpAgent(nodes.Get(0))->AddCla(cla0);

        // Node 1 UDP CLA
        Ptr<UdpCla> cla1 = CreateObject<UdpCla>();
        cla1->AddNeighbour("dtn://node0/", iface01.GetAddress(0));
        cla1->AddNeighbour("dtn://node2/", iface12.GetAddress(1));
        BpHelper::GetBpAgent(nodes.Get(1))->AddCla(cla1);

        // Node 2 UDP CLA
        Ptr<UdpCla> cla2 = CreateObject<UdpCla>();
        cla2->AddNeighbour("dtn://node1/", iface12.GetAddress(0));
        BpHelper::GetBpAgent(nodes.Get(2))->AddCla(cla2);
    }

    // ── Application callbacks ─────────────────────────────────────────────────

    // node2 will receive the bundle
    BpHelper::GetBpAgent(nodes.Get(2))->SetReceiveCallback(
        MakeCallback(&OnBundleDelivered));

    // ── Schedule bundle transmission ──────────────────────────────────────────

    Simulator::Schedule(Seconds(1.0), [&]()
    {
        Ptr<BpAgent> src = BpHelper::GetBpAgent(nodes.Get(0));
        Ptr<Packet>  pkt = Create<Packet>(512);   // 512 byte payload
        std::string  key = src->SendBundle("dtn://node2/", pkt, 3600);
        std::cout << "1.0s  SENT bundle key=" << key << std::endl;
    });

    // ── Run ───────────────────────────────────────────────────────────────────

    bpApps.Start(Seconds(0.0));
    bpApps.Stop(Seconds(100.0));
    Simulator::Stop(Seconds(100.0));
    Simulator::Run();

    // ── Stats ─────────────────────────────────────────────────────────────────
    std::cout << "\n=== Statistics ===\n";
    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        Ptr<BpAgent> agent = BpHelper::GetBpAgent(nodes.Get(i));
        std::cout << "node" << i
                  << " sent="      << agent->GetBundlesSent()
                  << " rcvd="      << agent->GetBundlesReceived()
                  << " delivered=" << agent->GetBundlesDelivered()
                  << " expired="   << agent->GetBundlesExpired()
                  << " dropped="   << agent->GetBundlesDropped()
                  << "\n";
    }

    Simulator::Destroy();
    return 0;
}
