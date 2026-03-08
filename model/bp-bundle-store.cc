#include "bp-bundle-store.h"
#include "ns3/log.h"
#include <vector>
#include <functional>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpBundleStore");

bool
BundleStore::Insert(BundlePtr bundle)
{
    NS_ASSERT_MSG(bundle, "BundleStore::Insert: null bundle");
    auto key = bundle->GetIdentityKey();
    if (m_store.count(key))
    {
        NS_LOG_DEBUG("BundleStore: duplicate bundle, key=" << key);
        return false;
    }
    m_store[key] = bundle;
    NS_LOG_DEBUG("BundleStore: inserted key=" << key
                 << " storeSize=" << m_store.size());
    return true;
}

BundlePtr
BundleStore::Find(const std::string& key) const
{
    auto it = m_store.find(key);
    return (it != m_store.end()) ? it->second : nullptr;
}

void
BundleStore::Remove(const std::string& key)
{
    m_store.erase(key);
}

void
BundleStore::DiscardUnconstrainedBundles()
{
    for (auto it = m_store.begin(); it != m_store.end(); )
    {
        if (!it->second->HasAnyConstraint())
        {
            NS_LOG_DEBUG("BundleStore: discarding unconstrained bundle key="
                         << it->first);
            it = m_store.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

void
BundleStore::SweepExpiredBundles(uint64_t nowDtnSeconds,
                                 std::function<void(BundlePtr)> callback)
{
    std::vector<BundlePtr> expired;
    for (auto const& [key, bundle] : m_store)
    {
        if (bundle->IsExpired(nowDtnSeconds))
        {
            expired.push_back(bundle);
        }
    }

    for (auto& b : expired)
    {
        NS_LOG_DEBUG("BundleStore: sweeping expired bundle key=" << b->GetIdentityKey());
        if (callback) 
        {
            callback(b);
        }
        else 
        {
            Remove(b->GetIdentityKey());
        }
    }
}

void
BundleStore::ForEach(std::function<void(BundlePtr)> fn) const
{
    for (auto& [key, bundle] : m_store) fn(bundle);
}

std::vector<BundlePtr>
BundleStore::GetBundlesForDestination(const EndpointId& dest) const
{
    std::vector<BundlePtr> result;
    for (auto& [key, bundle] : m_store)
    {
        if (bundle->GetDestination() == dest)
            result.push_back(bundle);
    }
    return result;
}

} // namespace dtn
} // namespace ns3
