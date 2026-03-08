#include "bp-bundle.h"
#include "ns3/packet.h"
#include <sstream>

namespace ns3 {
namespace dtn {

Bundle::Bundle()
    : m_payload(ns3::Create<Packet>())
{}

uint32_t
Bundle::GetPayloadSize() const
{
    return m_payload ? m_payload->GetSize() : 0;
}

bool
Bundle::IsExpired(uint64_t nowDtnSeconds) const
{
    return nowDtnSeconds > (m_primaryHeader.GetCreationTime() +
                            m_primaryHeader.GetLifetime());
}

std::string
Bundle::GetIdentityKey() const
{
    std::ostringstream oss;
    oss << m_primaryHeader.GetSource().GetUri()
        << ";" << m_primaryHeader.GetCreationTime()
        << ";" << m_primaryHeader.GetCreationSeqNo();
    if (m_primaryHeader.HasFlag(BpFlags::IS_FRAGMENT))
    {
        oss << ";" << m_primaryHeader.GetFragmentOffset()
            << ";" << m_primaryHeader.GetTotalAduLength();
    }
    return oss.str();
}

} // namespace dtn
} // namespace ns3
