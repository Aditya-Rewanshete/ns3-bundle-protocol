# 02 - Architecture and the Bundle Protocol Agent (BPA)

*Files explained: `bp-agent.h`, `bp-agent.cc`*

The `BpAgent` class is the central coordinator of this module, implementing the core of RFC 5050 Section 5 (Bundle Processing). It inherits from `ns3::Application`, which allows it to attach to an `ns3::Node`, participate in ns-3's event cycle, start/stop at scheduled simulation times, and expose attributes to ns-3 configuration scripts.

## Core State & Members

If you open `bp-agent.h`, you'll see several critical state members:
- `m_localEid`: The `EndpointId` assigned to this node (e.g., `dtn://node0/app`).
- `m_routing`: A pointer to the active `DtnRoutingBase` implementation (like your CGR module).
- `m_store`: The `BundleStore` object used for retaining bundles in memory.
- `m_clas`: A `std::map<std::string, Ptr<ConvergenceLayerAdapter>>`. This holds the mapping of CLA names (like `"udp"`) to their actual instantiated adapter objects.
- `m_expirySweepEvent`: An `ns3::EventId` tracking the recurring timer that triggers bundle deletion.
- Statistics counters (`m_statSent`, `m_statReceived`, etc.) used for simulation metrics.

## Step-by-Step Code Execution Paths

### 1. Initialization (`StartApplication()`)
When the ns-3 simulation hits the start time assigned to this application, `StartApplication()` is triggered:
1. Validations: It `NS_ASSERT`s that `m_routing`, `m_clas`, and `m_localEid` have been configured.
2. It calls `SetNode(GetNode())` on the routing protocol and all CLAs, passing down the underlying ns-3 node pointer so they can access IPv4 stacks or mobility models.
3. It calls `StartListening()` on every registered Convergence Layer Adapter.
4. It calls `ScheduleExpirySweep()` to kick off the background cleanup timer.

### 2. Transmitting Data Locally (`SendBundle()`)
Located at `bp-agent.cc` line ~120. When the local application wants to send data:
1. The method takes a `destEid`, a payload (`ns3::Packet`), a `lifetime`, and a `custodyReq` flag.
2. It generates a new `Bundle` via `MakeBundle()`.
3. It populates the `BpHeader` (Version 6, Source, Destination, Custodian). The creation time is generated via `GetDtnNow()` (which maps `Simulator::Now()` to a DTN Epoch time) and an auto-incrementing `NextSeqNo()`.
4. **Custody**: If `custodyReq` is true, the `CUSTODY_REQUESTED` flag is set. Crucially, the local node implies acceptance of custody by adding the `RC_CUSTODY_ACCEPTED` retention constraint.
5. It sets the state to `RC_DISPATCH_PENDING`, inserts the bundle into `m_store`, and fires `DoDispatch()`.

### 3. The Dispatch Loop (`DoDispatch()`)
RFC 5050 Section 5.3. This is the junction box for all bundles (both newly created ones and ones received from the network).
- **Rule 1**: Does `bundle->GetDestination()` match `m_localEid`? If so, we are the terminal destination. Call `DoLocalDeliver()`.
- **Rule 2**: Otherwise, the bundle needs to travel further. Call `DoForward()`.

### 4. Forwarding a Bundle (`DoForward()`)
RFC 5050 Section 5.4.
1. The constraint shifts from `RC_DISPATCH_PENDING` to `RC_FORWARD_PENDING`.
2. It asks the routing module (`m_routing->ComputeRoutes()`) for a list of `RouteEntry` structs.
3. If no routes exist, the bundle fails forwarding. It increments `m_statDropped` and calls `DoDelete(bundle, RC_NO_ROUTE)`.
4. If a route exists, it takes the best one (`routes[0]`).
5. It looks up the correct CLA via `GetCla(route.claName)`.
6. **Time-Deferred Sending**: If `route.earliestTx` is in the future `(> Simulator::Now())`, it schedules a simulated event using `Simulator::Schedule(delay, ...)` to fire the `cla->SendBundle()` method at exactly the right time. Otherwise, it sends it immediately.

### 5. CLA Callbacks
When a CLA finishes sending (or failing to send) a bundle over the wire, it invokes `BpAgent::OnSendComplete()`.
- If successful: It removes `RC_FORWARD_PENDING` and tells the router `NotifyForwardingSuccess`. It then runs `m_store.DiscardUnconstrainedBundles()` to garbage-collect the memory.
- If failed: It informs the router (`NotifyForwardingFailure`) and deletes the bundle with reason `RC_NO_TIMELY_CONTACT`.

When a CLA receives a new bundle from the network, it invokes `BpAgent::OnBundleReceived()`.
1. It adds `RC_DISPATCH_PENDING`.
2. **Redundant Custody Check** (Section 5.6 Step 4): If the bundle demands custody, the agent checks if it *already* has this exact bundle in `m_store` marked as `RC_CUSTODY_ACCEPTED`. If so, it generates a "Redundant Reception" custody signal and stops processing.
3. Otherwise, it inserts it into `m_store` and pushes it into `DoDispatch()`.

### 6. Deletion (`DoDelete()`)
When a bundle expires or routes fail permanently:
- If the local node is the current custodian (`HasConstraint(RC_CUSTODY_ACCEPTED)`), it theoretically needs to release custody.
- It violently removes all constraints (`RC_DISPATCH_PENDING`, `RC_FORWARD_PENDING`, `RC_REASSEMBLY_PENDING`) and calls `DoDiscard()`, which pulls the pointer completely out of `m_store`.
