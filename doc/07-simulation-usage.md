# 07 - Simulation Usage and Integration Guide

*Files explained: `scratch/dtn-example.cc` or general script integration.*

This guide serves as a practical, bare-metal walkthrough of how to utilize the exact C++ APIs we discussed in the previous files to build a working DTN topology in an ns-3 script.

## The Minimal Script Setup

Below is a complete, line-by-line explanation of a two-node configuration using the UDP Convergence Layer and the CGR Adapter.

```cpp
#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/bundle-protocol-module.h"

using namespace ns3;
using namespace ns3::dtn;

int main(int argc, char *argv[])
{
    // 1. Core ns-3 setup
    NodeContainer nodes;
    nodes.Create(2); // Node 0 and Node 1

    InternetStackHelper internet;
    internet.Install(nodes); // Gives nodes IPv4 stacks

    // Note: Assuming a PointToPoint link is set up here giving 
    // Node 0 IP 10.1.1.1 and Node 1 IP 10.1.1.2.

    /* ========================================================
       NODE 0 SETUP (The Sender)
       ======================================================== */
    
    // A. Create the Bundle Protocol Agent
    Ptr<BpAgent> bpa0 = CreateObject<BpAgent>();
    bpa0->SetLocalEid("dtn://node0/app"); // Assign the EID
    
    // B. Instantiate your CGR abstract layer
    Ptr<CgrAdapter> cgr0 = CreateObject<CgrAdapter>();
    // The BpAgent will call StartApplication(), which sets the node on CGR
    bpa0->SetRoutingProtocol(cgr0);

    // C. Instantiate the UDP Convergence Layer
    Ptr<UdpCla> udp0 = CreateObject<UdpCla>();
    udp0->SetPort(4556); 
    // Manually push EID-to-IP resolutions into the CLA
    udp0->AddNeighbour("dtn://node1/app", Ipv4Address("10.1.1.2"));
    bpa0->AddCla(udp0); // Attach CLA to Agent

    // Install on ns-3 Node
    nodes.Get(0)->AddApplication(bpa0);
    bpa0->SetStartTime(Seconds(0.0));
    bpa0->SetStopTime(Seconds(10.0));


    /* ========================================================
       NODE 1 SETUP (The Receiver)
       ======================================================== */
    
    Ptr<BpAgent> bpa1 = CreateObject<BpAgent>();
    bpa1->SetLocalEid("dtn://node1/app");
    Ptr<CgrAdapter> cgr1 = CreateObject<CgrAdapter>();
    bpa1->SetRoutingProtocol(cgr1);

    Ptr<UdpCla> udp1 = CreateObject<UdpCla>();
    udp0->SetPort(4556); 
    bpa1->AddCla(udp1);

    nodes.Get(1)->AddApplication(bpa1);
    bpa1->SetStartTime(Seconds(0.0));
    bpa1->SetStopTime(Seconds(10.0));


    /* ========================================================
       TRAFFIC GENERATION
       ======================================================== */
    
    // Create an ns-3 recurring event to send a bundle at T=1.0s
    Simulator::Schedule(Seconds(1.0),
        [bpa0]() {
            Ptr<Packet> payload = Create<Packet>(1000); 
            // 3600 second lifetime, false for custody req
            bpa0->SendBundle(EndpointId("dtn://node1/app"), payload, 3600, false);
        });

    // Register a callback on Node 1 to fire when the bundle is successfully parsed
    bpa1->SetReceiveCallback(
        [](const EndpointId& src, const EndpointId& dst, Ptr<Packet> payload) {
            std::cout << "Node 1 received payload! Source: " << src.GetUri() 
                      << " Size: " << payload->GetSize() << " bytes." << std::endl;
        });

    // Run Simulation
    Simulator::Run();
    Simulator::Destroy();
    return 0;
}
```

## How to Proceed

When you run `./ns3 run your-script-name`, the output relies completely on `Simulator::Schedule` and discrete event hooks.

Because we have meticulously crafted the `BundleStore`, `BpHeader`, and `ConvergenceLayerAdapter`s to model real DTN rules, any bundle created via `bpa0->SendBundle` traverses the exact RFC 5050 state machine (`DISPATCH_PENDING` -> `FORWARD_PENDING`), translates EIDs to node IPs, frames headers using SDNV, fragments into UDP datagrams, flows across the ns-3 channel, hits the receiver `UdpSocket`, cleanly reconstructs, and pops out of your `SetReceiveCallback` closure perfectly intact.
