/**
 * \file bp-custody-expiration.cc
 * \brief Complex Example: Custody Transfer & Memory Management
 *
 * This script focuses on the strict RFC 5050 procedures around Bundle Storage,
 * Retention Constraints, and the Lifetime (expiration) counter.
 *
 * Scenario:
 * Node 0 wants to send a bundle to Node 1. However, we intentionally DO NOT
 * configure a route/CLA neighbour map to Node 1.
 * 
 * Node 0 generate a bundle with the Custody Requested flag. Because there is
 * no route, the forwarding attempt fails immediately. However, because Custody
 * was requested locally, Node 0 applies the `RC_CUSTODY_ACCEPTED` retention
 * constraint.
 * 
 * We observe that the bundle is securely held in the `BundleStore` for its
 * entire lifetime. Finally, the simulated time hits the Lifetime bound, and
 * the continuous `DoExpirySweep` mechanism clears it from RAM.
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/bundle-protocol-module.h"

using namespace ns3;
using namespace ns3::dtn;

NS_LOG_COMPONENT_DEFINE("BpCustodyExpirationExample");

int 
main(int argc, char *argv[])
{
    // Enable relevant logging to see exact state transitions
    LogComponentEnable("BpAgent", LOG_LEVEL_INFO);
    LogComponentEnable("BpBundleStore", LOG_LEVEL_LOGIC); // Enables deep memory logs
    LogComponentEnable("BpCustodyExpirationExample", LOG_LEVEL_INFO);

    NodeContainer nodes;
    nodes.Create(1); // Only need 1 node to demonstrate the local buffer

    InternetStackHelper internet;
    internet.Install(nodes);

    // Create Agent
    Ptr<BpAgent> bp0 = CreateObject<BpAgent>();
    bp0->SetAttribute("ExpirySweepInterval", TimeValue(Seconds(1.0)));
    bp0->SetLocalEid("dtn://sat/app");
    bp0->SetRoutingProtocol(CreateObject<CgrAdapter>());

    // We add a dummy CLA to satisfy BpAgent's startup assertion, 
    // but the node remains completely disconnected (no peers).
    Ptr<UdpCla> udp0 = CreateObject<UdpCla>();
    udp0->SetPort(4556);
    bp0->AddCla(udp0);

    nodes.Get(0)->AddApplication(bp0);
    bp0->SetStartTime(Seconds(0.0));
    bp0->SetStopTime(Seconds(20.0)); // Run for 20 seconds

    // Inject a bundle at T=1.0s with ONLY a 10 second lifetime.
    // Notice that custodyRequested is set to TRUE.
    Simulator::Schedule(Seconds(1.0),
        [bp0]() {
            NS_LOG_INFO(Simulator::Now().GetSeconds() << "s: Generating Bundle with 10s Lifetime and CUSTODY REQUESTED.");
            Ptr<Packet> payload = Create<Packet>(100); 
            
            // SendBundle(dest, payload, lifetime, custodyReq)
            bp0->SendBundle(EndpointId("dtn://earth/app"), payload, 10, true);
        });

    // Schedule periodic pings to check the BundleStore status
    auto checkFunc = [bp0]() {
        NS_LOG_INFO("Time is " << Simulator::Now().GetSeconds() 
                    << "s. Bundles currently in active memory: " 
                    << bp0->GetStore().Size());
    };

    Simulator::Schedule(Seconds(2.0), checkFunc);
    Simulator::Schedule(Seconds(5.0), checkFunc);
    Simulator::Schedule(Seconds(10.0), checkFunc);
    
    // At exactly T=11.0s, the bundle (created at T=1.0) mathematically exceeds
    // its 10 second DTN epoch lifetime. The immediate next sweep will destroy it.
    Simulator::Schedule(Seconds(12.0), checkFunc);
    Simulator::Schedule(Seconds(15.0), checkFunc);

    Simulator::Stop(Seconds(20.0));
    Simulator::Run();
    Simulator::Destroy();

    return 0;
}
