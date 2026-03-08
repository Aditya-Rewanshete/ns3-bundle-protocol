#ifndef BP_BUNDLE_STORE_H
#define BP_BUNDLE_STORE_H

/**
 * \file bp-bundle-store.h
 * \brief In-memory bundle store for the Bundle Protocol Agent.
 *
 * Manages the lifecycle of bundles at a node:
 *   - Insertion and lookup by identity key.
 *   - Removal once all retention constraints are cleared.
 *   - Expired bundle sweeping.
 */

#include "bp-bundle.h"
#include <map>
#include <vector>
#include <functional>

namespace ns3 {
namespace dtn {

class BundleStore
{
public:
    BundleStore()  = default;
    ~BundleStore() = default;

    /**
     * \brief Store a bundle. Returns false if an identical bundle
     *        (same identity key) already exists.
     */
    bool Insert(BundlePtr bundle);

    /**
     * \brief Look up a bundle by identity key.
     * \return nullptr if not found.
     */
    BundlePtr Find(const std::string& key) const;

    /**
     * \brief Convenience: find a bundle matching another bundle's identity.
     */
    BundlePtr Find(const Bundle& ref) const
    { return Find(ref.GetIdentityKey()); }

    /**
     * \brief Remove a bundle from the store. Safe to call even if not present.
     */
    void Remove(const std::string& key);
    void Remove(const BundlePtr& b) { if (b) Remove(b->GetIdentityKey()); }

    /**
     * \brief Remove all bundles that have no remaining retention constraints.
     * Should be called periodically or after modifying retention constraints.
     */
    void DiscardUnconstrainedBundles();

    /**
     * \brief Remove all bundles that have expired.
     * \param nowDtnSeconds  Current time in DTN epoch seconds.
     * \param callback  Called for each expired bundle before removal (may be null).
     */
    void SweepExpiredBundles(uint64_t nowDtnSeconds,
                             std::function<void(BundlePtr)> callback = nullptr);

    /**
     * \brief Iterate over all stored bundles.
     */
    void ForEach(std::function<void(BundlePtr)> fn) const;

    /**
     * \brief Return bundles whose destination matches a given EID.
     */
    std::vector<BundlePtr> GetBundlesForDestination(const EndpointId& dest) const;

    uint32_t Size() const { return static_cast<uint32_t>(m_store.size()); }
    bool     Empty() const { return m_store.empty(); }

private:
    // key → bundle
    std::map<std::string, BundlePtr> m_store;
};

} // namespace dtn
} // namespace ns3

#endif // BP_BUNDLE_STORE_H
