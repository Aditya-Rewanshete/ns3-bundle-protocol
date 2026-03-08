#ifndef BP_ENDPOINT_ID_H
#define BP_ENDPOINT_ID_H

/**
 * \file bp-endpoint-id.h
 * \brief Bundle Endpoint ID (EID) representation.
 *
 * RFC 5050 §4.4: Each EID is a URI of the form "<scheme>:<SSP>".
 * The special null endpoint is "dtn:none".
 *
 * Examples:
 *   dtn://node1/app
 *   ipn:1.1
 *   dtn:none
 */

#include <string>
#include <ostream>

namespace ns3 {
namespace dtn {

class EndpointId
{
public:
    EndpointId();
    explicit EndpointId(const std::string& uri);
    EndpointId(const std::string& scheme, const std::string& ssp);

    /** The well-known null endpoint "dtn:none". */
    static EndpointId Null();

    // Accessors
    const std::string& GetScheme() const { return m_scheme; }
    const std::string& GetSsp()    const { return m_ssp;    }
    std::string        GetUri()    const { return m_scheme + ":" + m_ssp; }

    bool IsNull()  const;
    bool IsValid() const;

    bool operator==(const EndpointId& o) const;
    bool operator!=(const EndpointId& o) const;
    bool operator< (const EndpointId& o) const;   // for use as map key

    friend std::ostream& operator<<(std::ostream& os, const EndpointId& eid);

private:
    std::string m_scheme;
    std::string m_ssp;
};

} // namespace dtn
} // namespace ns3

#endif // BP_ENDPOINT_ID_H
