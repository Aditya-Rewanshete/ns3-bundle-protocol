#include "bp-endpoint-id.h"
#include <stdexcept>

namespace ns3 {
namespace dtn {

EndpointId::EndpointId()
    : m_scheme("dtn"), m_ssp("none")
{}

EndpointId::EndpointId(const std::string& uri)
{
    auto pos = uri.find(':');
    if (pos == std::string::npos)
        throw std::invalid_argument("EndpointId: no ':' in URI: " + uri);
    m_scheme = uri.substr(0, pos);
    m_ssp    = uri.substr(pos + 1);
}

EndpointId::EndpointId(const std::string& scheme, const std::string& ssp)
    : m_scheme(scheme), m_ssp(ssp)
{}

EndpointId
EndpointId::Null()
{
    return EndpointId("dtn", "none");
}

bool
EndpointId::IsNull() const
{
    return m_scheme == "dtn" && m_ssp == "none";
}

bool
EndpointId::IsValid() const
{
    return !m_scheme.empty() && !m_ssp.empty();
}

bool
EndpointId::operator==(const EndpointId& o) const
{
    return m_scheme == o.m_scheme && m_ssp == o.m_ssp;
}

bool
EndpointId::operator!=(const EndpointId& o) const
{
    return !(*this == o);
}

bool
EndpointId::operator<(const EndpointId& o) const
{
    if (m_scheme != o.m_scheme) return m_scheme < o.m_scheme;
    return m_ssp < o.m_ssp;
}

std::ostream&
operator<<(std::ostream& os, const EndpointId& eid)
{
    return os << eid.GetUri();
}

} // namespace dtn
} // namespace ns3
