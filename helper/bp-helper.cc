#include "bp-helper.h"
#include "ns3/log.h"
#include "ns3/names.h"
#include "ns3/uinteger.h"
#include "ns3/ipv4-address.h"
#include "ns3/application-container.h"
#include "ns3/node-container.h"
#include "ns3/ipv4-interface-container.h"
#include <vector>
#include <sstream>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpHelper");

BpHelper::BpHelper()
{
    m_factory.SetTypeId("ns3::dtn::BpAgent");
}

void
BpHelper::SetAttribute(const std::string& name, const AttributeValue& value)
{
    m_factory.Set(name, value);
}

void
BpHelper::SetRoutingProtocol(Ptr<DtnRoutingBase> routing)
{
    NS_ASSERT_MSG(routing, "BpHelper::SetRoutingProtocol: null routing");
    m_routing = routing;
}

std::string
BpHelper::GetEidForNode(uint32_t nodeId) const
{
    auto it = m_nodeEids.find(nodeId);
    if (it != m_nodeEids.end()) return it->second;
    // Auto-generate
    std::ostringstream oss;
    oss << "dtn://node" << nodeId << "/";
    return oss.str();
}

// ── Install ───────────────────────────────────────────────────────────────────

ApplicationContainer
BpHelper::Install(Ptr<Node> node) const
{
    NS_ASSERT_MSG(m_routing, "BpHelper: no routing protocol set");

    Ptr<BpAgent> agent = m_factory.Create<BpAgent>();
    agent->SetLocalEid(GetEidForNode(node->GetId()));
    agent->SetRoutingProtocol(m_routing);

    node->AddApplication(agent);
    return ApplicationContainer(agent);
}

ApplicationContainer
BpHelper::Install(NodeContainer nodes) const
{
    ApplicationContainer apps;
    for (auto it = nodes.Begin(); it != nodes.End(); ++it)
        apps.Add(Install(*it));
    return apps;
}

// ── UDP CLA ───────────────────────────────────────────────────────────────────

void
BpHelper::AddUdpCla(NodeContainer          nodes,
                    Ipv4InterfaceContainer  addrs,
                    uint16_t               port) const
{
    NS_ASSERT_MSG(nodes.GetN() == addrs.GetN(),
                  "BpHelper::AddUdpCla: nodes and addrs must be same size");

    // First pass: create CLAs and attach to agents
    std::vector<Ptr<UdpCla>> clas(nodes.GetN());
    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        Ptr<UdpCla> cla = CreateObject<UdpCla>();
        cla->SetPort(port);
        clas[i] = cla;

        Ptr<BpAgent> agent = GetBpAgent(nodes.Get(i));
        NS_ASSERT_MSG(agent, "BpHelper::AddUdpCla: BpAgent not installed on node "
                             << nodes.Get(i)->GetId());
        agent->AddCla(cla);
    }

    // Second pass: populate neighbour tables (all-to-all)
    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        for (uint32_t j = 0; j < nodes.GetN(); j++)
        {
            if (i == j) continue;
            std::string eid = GetEidForNode(nodes.Get(j)->GetId());
            Ipv4Address addr = addrs.GetAddress(j);
            clas[i]->AddNeighbour(eid, addr);
        }
    }
}

// ── TCP CLA ───────────────────────────────────────────────────────────────────

void
BpHelper::AddTcpCla(NodeContainer          nodes,
                    Ipv4InterfaceContainer  addrs,
                    uint16_t               port) const
{
    NS_ASSERT_MSG(nodes.GetN() == addrs.GetN(),
                  "BpHelper::AddTcpCla: nodes and addrs must be same size");

    std::vector<Ptr<TcpCla>> clas(nodes.GetN());
    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        Ptr<TcpCla> cla = CreateObject<TcpCla>();
        cla->SetPort(port);
        clas[i] = cla;

        Ptr<BpAgent> agent = GetBpAgent(nodes.Get(i));
        NS_ASSERT_MSG(agent, "BpHelper::AddTcpCla: BpAgent not installed on node "
                             << nodes.Get(i)->GetId());
        agent->AddCla(cla);
    }

    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        for (uint32_t j = 0; j < nodes.GetN(); j++)
        {
            if (i == j) continue;
            std::string eid = GetEidForNode(nodes.Get(j)->GetId());
            clas[i]->AddNeighbour(eid, addrs.GetAddress(j));
        }
    }
}

// ── LTP CLA ───────────────────────────────────────────────────────────────────

void
BpHelper::AddLtpCla(NodeContainer                nodes,
                    const std::vector<uint64_t>& engineIds) const
{
    NS_ASSERT_MSG(nodes.GetN() == engineIds.size(),
                  "BpHelper::AddLtpCla: nodes and engineIds must be same size");

    std::vector<Ptr<LtpCla>> clas(nodes.GetN());
    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        Ptr<LtpCla> cla = CreateObject<LtpCla>();
        cla->SetLocalEngineId(engineIds[i]);
        clas[i] = cla;

        Ptr<BpAgent> agent = GetBpAgent(nodes.Get(i));
        NS_ASSERT_MSG(agent, "BpHelper::AddLtpCla: BpAgent not installed on node "
                             << nodes.Get(i)->GetId());
        agent->AddCla(cla);
    }

    for (uint32_t i = 0; i < nodes.GetN(); i++)
    {
        for (uint32_t j = 0; j < nodes.GetN(); j++)
        {
            if (i == j) continue;
            std::string eid = GetEidForNode(nodes.Get(j)->GetId());
            clas[i]->AddNeighbour(eid, engineIds[j]);
        }
    }
}

// ── GetBpAgent ────────────────────────────────────────────────────────────────

Ptr<BpAgent>
BpHelper::GetBpAgent(Ptr<Node> node, uint32_t appIndex)
{
    return node->GetApplication(appIndex)->GetObject<BpAgent>();
}

} // namespace dtn
} // namespace ns3
