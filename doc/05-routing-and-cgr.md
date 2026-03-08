# 05 - Routing Abstractions and Contact Graph Routing (CGR)

*Files explained: `bp-routing-base.h/.cc`, `bp-cgr-adapter.h/.cc`*

DTN routing fundamentally differs from terrestrial IP routing. Instead of routing over currently available hardware links, a DTN router uses a deterministic (or probabilistic) schedule of future contacts to route messages *through time and space*.

This logic is highly complex, so we cleanly isolate it from the `BpAgent` via the `DtnRoutingBase` interface.

## 1. `DtnRoutingBase` (The Pure Virtual API)

Look at `bp-routing-base.h`. Any routing module (like your `src/cgr`) must inherit from this `ns3::Object`. 

### The `RouteEntry` Struct
Whenever the `BpAgent` wants to forward a bundle, it requires from the router a `std::vector<RouteEntry>`, sorted from best to worst path.
A `RouteEntry` is the exact instruction set for transit:
- `nextHopEid` (`EndpointId`): Who is the next receiver?
- `nextHopNodeId` (`int32_t`): The ns-3 internal `Node` ID (used by the CLA to lookup physical interfaces or IPv4 addresses).
- `claName` (`std::string`): The precise Convergence Layer string to use (e.g., `"udp"`, `"ltp"`).
- `earliestTx` (`ns3::Time`): The precise simulation timestamp at which the transmission should physically execute.
- `deadline` (`ns3::Time`): When this given route physically expires/closes.

### The Feedback Engine
Routing is dynamic. CGR specifically tracks "Contact Volume" (how many bytes are left in a given pass over a contact window).
- `NotifyForwardingSuccess()`
- `NotifyForwardingFailure()`
The `BpAgent` calls these when the CLA confirms bytes have physically passed the socket, allowing your CGR algorithm to linearly decrease the available bytes on that specific graph edge.

---

## 2. Unpacking the `CgrAdapter`

`bp-cgr-adapter.h` & `.cc` represent the connective tissue between the ns-3 `BpAgent` and your custom Contact Graph Routing C++ algorithm.

### Converting ID Spaces (`NodeIdToEid`)
The biggest challenge between pure DTN and ns-3 simulation is ID translation. 
- ns-3 uses `uint32_t nodeId` (e.g., node `0`, `1`, `2`).
- DTN uses URIs (`dtn://node0/app`).
- The `m_nodeEidMap` is a raw reverse-lookup table `std::map<uint32_t, EndpointId>` that translates these identifiers for CGR (which typically works on integers to perform Dijkstra operations rapidly).

### The CGR Stub: `ComputeRoutes`
Look at line ~33 in `bp-cgr-adapter.cc`.
1. It retrieves the current simulation time (`Simulator::Now().GetSeconds()`).
2. It fetches the bundle's `GetLifetime()` to compute the total `bundleDeadline`.
3. It determines the `bundleSize` from `bundle->GetPayloadSize()`.

**The Hand-off to Your Logic**:
Currently, the adapter has a *Stub block* that attempts to immediately route the bundle over a direct 1-hop path.
To plug your CGR in:
1. Replace the block from `// TODO` to `// END STUB`.
2. Pass `destNodeId`, `bundleDeadline`, and `bundleSize` into your CGR algorithm.
3. Your CGR runs its Modified Dijkstra over its internally-stored Contact Plan.
4. Your CGR returns a path (or multiple paths for redundancy).
5. You parse your paths into `ns3::dtn::RouteEntry` objects, set the `earliestTx` to the start time of the first contact in that CGR path, and push it to the `routes` vector.
