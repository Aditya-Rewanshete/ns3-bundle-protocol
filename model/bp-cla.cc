#include "bp-cla.h"

namespace ns3 {
namespace dtn {

NS_OBJECT_ENSURE_REGISTERED(ConvergenceLayerAdapter);

TypeId
ConvergenceLayerAdapter::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::ConvergenceLayerAdapter")
        .SetParent<Object>()
        .SetGroupName("BundleProtocol");
    return tid;
}

} // namespace dtn
} // namespace ns3
