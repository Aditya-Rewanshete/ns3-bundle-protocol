#include "bp-routing-base.h"

namespace ns3 {
namespace dtn {

NS_OBJECT_ENSURE_REGISTERED(DtnRoutingBase);

TypeId
DtnRoutingBase::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::DtnRoutingBase")
        .SetParent<Object>()
        .SetGroupName("BundleProtocol");
    return tid;
}

} // namespace dtn
} // namespace ns3
