#ifndef BP_HELPER_H
#define BP_HELPER_H

/**
 * \file bp-helper.h
 * \brief Helper class for setting up a Bundle Protocol simulation in ns3.
 *
 * BpHelper installs BpAgent applications on nodes and wires together
 * the CLAs, routing protocol, and EID configuration.
 *
 * TYPICAL USAGE
 * ─────────────
 *
 *   NodeContainer nodes;
 *   nodes.Create(4);
 *
 *   // Set up internet stack on nodes (needed for UDP/TCP CLAs)
 *   InternetStackHelper internet;
 *   internet.Install(nodes);
 *   // ... assign IP addresses ...
 *
 *   // Create and configure CGR adapter
 *   auto cgr = CreateObject<CgrAdapter>();
 *   // cgr->SetCgrEngine(yourCgrEngine);   // ← wire in your CGR module
 *
 *   // Build EID table: node index → EID string
 *   std::map<uint32_t, std::string> eids = {
 *       {0, "dtn://node0/"},
 *       {1, "dtn://node1/"},
 *       {2, "dtn://node2/"},
 *       {3, "dtn://node3/"},
 *   };
 *   for (auto& [id, eid] : eids)
 *       cgr->RegisterNodeEid(id, eid);
 *
 *   // Install BP on all nodes
 *   BpHelper bpHelper;
 *   bpHelper.SetRoutingProtocol(cgr);
 *   bpHelper.SetAttribute("ExpirySweepInterval", TimeValue(Seconds(5)));
 *   ApplicationContainer apps = bpHelper.Install(nodes);
 *
 *   // Add CLAs (one UDP CLA per node)
 *   bpHelper.AddUdpCla(nodes, addresses, 4556);
 *
 *   // Register delivery callbacks
 *   Ptr<BpAgent> dst = bpHelper.GetBpAgent(nodes.Get(3));
 *   dst->SetReceiveCallback(...);
 *
 *   apps.Start(Seconds(0));
 *   apps.Stop(Seconds(1000));
 *
 *   // Send a bundle
 *   Ptr<BpAgent> src = bpHelper.GetBpAgent(nodes.Get(0));
 *   src->SendBundle("dtn://node3/", Create<Packet>(1024));
 */

#include "../model/bp-agent.h"
#include "../model/bp-cgr-adapter.h"
#include "../model/bp-cla-udp.h"
#include "../model/bp-cla-tcp.h"
#include "../model/bp-cla-ltp.h"
#include "ns3/application-container.h"
#include "ns3/node-container.h"
#include "ns3/object-factory.h"
#include "ns3/ipv4-interface-container.h"
#include "ns3/nstime.h"
#include <map>
#include <vector>
#include <string>

namespace ns3 {
namespace dtn {

class BpHelper
{
public:
    BpHelper();

    /**
     * \brief Set an attribute on each BpAgent created by Install().
     */
    void SetAttribute(const std::string& name, const AttributeValue& value);

    /**
     * \brief Set the routing protocol to use.
     *
     * The same routing object is shared across all installed nodes.
     * If each node needs its own routing state (typical for CGR), call
     * this once; CgrAdapter::SetNode() is called per-node at startup.
     */
    void SetRoutingProtocol(Ptr<DtnRoutingBase> routing);

    /**
     * \brief Install a BpAgent on each node in the container.
     *
     * EIDs are auto-generated as "dtn://node<id>/" unless overridden
     * via SetNodeEid() before calling Install().
     */
    ApplicationContainer Install(NodeContainer nodes) const;
    ApplicationContainer Install(Ptr<Node> node) const;

    /**
     * \brief Override the EID for a specific node.
     * Must be called before Install().
     */
    void SetNodeEid(uint32_t nodeId, const std::string& eid)
    { m_nodeEids[nodeId] = eid; }

    // ── CLA installation helpers ──────────────────────────────────────────────

    /**
     * \brief Add a UDP CLA to each node.
     *
     * \param nodes    Nodes to configure.
     * \param addrs    IPv4 addresses (must correspond 1:1 with nodes).
     * \param port     UDP port (default 4556).
     *
     * Automatically populates the neighbour table of each UdpCla so that
     * every node can reach every other node.
     */
    void AddUdpCla(NodeContainer            nodes,
                   Ipv4InterfaceContainer   addrs,
                   uint16_t                 port = 4556) const;

    /**
     * \brief Add a TCP CLA to each node.
     */
    void AddTcpCla(NodeContainer            nodes,
                   Ipv4InterfaceContainer   addrs,
                   uint16_t                 port = 4556) const;

    /**
     * \brief Add an LTP CLA to each node.
     *
     * \param nodes       Nodes to configure.
     * \param engineIds   LTP engine IDs (must correspond 1:1 with nodes).
     */
    void AddLtpCla(NodeContainer               nodes,
                   const std::vector<uint64_t>& engineIds) const;

    // ── Accessors ─────────────────────────────────────────────────────────────

    /**
     * \brief Retrieve the BpAgent installed on a node.
     */
    static Ptr<BpAgent> GetBpAgent(Ptr<Node> node, uint32_t appIndex = 0);

private:
    std::string GetEidForNode(uint32_t nodeId) const;

    ObjectFactory                      m_factory;
    Ptr<DtnRoutingBase>                m_routing;
    mutable std::map<uint32_t, std::string> m_nodeEids;
};

} // namespace dtn
} // namespace ns3

#endif // BP_HELPER_H
