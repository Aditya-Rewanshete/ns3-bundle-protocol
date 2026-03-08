# 04 - Bundle Storage and Memory Management

*Files explained: `bp-bundle-store.h`, `bp-bundle-store.cc`*

Because Delay-Tolerant Networks operate on a "Store-and-Forward" paradigm, the `BundleStore` is the critical buffer manager. It directly implements Section 5.14 of RFC 5050 (Discarding a bundle) and Section 5.5 (Bundle Deletion).

## The Data Structure: `std::map<std::string, BundlePtr>`

If you open `bp-bundle-store.h`, you'll see `m_store` is implemented as a `std::map`.
- The **value** is a `BundlePtr` (which is a `std::shared_ptr<Bundle>`). By using shared pointers, the `BpAgent`, the `Router`, and the `CLA` can all hold references to the same object simultaneously without causing segmentation faults when it is erased from the map.
- The **key** is the `std::string` emitted by `Bundle::GetIdentityKey()` (e.g., `"dtn://node0/app;86400;1"`).

## Core Buffer Operations

### 1. Insertion & Duplicate Defense (`Insert(BundlePtr)`)
When `BpAgent` calls `Insert()`:
1. It fetches the Identity Key from the bundle.
2. It uses `m_store.count(key)` to determine if this bundle is currently occupying buffer space.
3. If it is already present, it rejects the insertion (`return false;`). This protects against looping bundles or redundant custody transfers over utilizing local node memory.

### 2. Discarding Unconstrained Bundles (`DiscardUnconstrainedBundles()`)
RFC 5050 dictates that memory can only be freed when a bundle has 0 constraints.
- Iterates across `m_store.begin()` to `m_store.end()`.
- Checks `!it->second->HasAnyConstraint()`.
- If true, calls `it = m_store.erase(it);`. The shared pointer drops its reference count, and if 0, the C++ heap deallocates the entire nested packet payload safely. 

### 3. Expiration Sweeping (`SweepExpiredBundles(...)`)
Bundles cannot live forever. Their `Lifetime` field explicitly designates their expiration in DTN Epoch seconds.
- `BpAgent::DoExpirySweep` passes in `nowDtnSeconds` and a `std::function` callback lambda.
- The `BundleStore` loops through the map.
- Calls `bundle->IsExpired(nowDtnSeconds)`.
- If true, it invokes the lambda callback (which tells `BpAgent` to update its `m_statExpired` statistic and officially "Delete" the bundle logically), and then the store physically erases it via `m_store.erase(it)`.
- **Note**: The iteration logic `++it` vs `it = erase(it)` cleanly avoids map iterator invalidation.

### 4. Fetching Logic (`GetBundlesForDestination()`)
When node-to-node contacts are established via routing, it's often more efficient to dump all bundles destined for a specific node at once.
- Iterates over the entire map.
- Evaluates `bundle->GetDestination() == dest`.
- Returns a `std::vector<BundlePtr>` of matching pointers to pump into the Convergence Layer Adapter sequentially.
