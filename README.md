# ns3-bundle-protocol

An ns-3 module implementing the **Bundle Protocol version 6 (BPv6)** as specified in [RFC 5050](https://datatracker.ietf.org/doc/html/rfc5050) for simulating **Delay-Tolerant Networks (DTN)**.

## Features

- **RFC 5050-compliant Bundle Protocol Agent (BPA)** — implements all core processing procedures (§5.2 – §5.14), including bundle creation, dispatch, forwarding, local delivery, deletion, and administrative record generation.
- **Custody Transfer Mechanics** — supports `CUSTODY_REQUESTED` bundles; BPA correctly retains bundles in the local store when no route is available and custody has been accepted (per §5.4.1).
- **Automated Expiry Sweep** — periodic background sweep (`DoExpirySweep`) removes bundles exceeding their DTN epoch lifetime, configurable via `ExpirySweepInterval` ns-3 attribute.
- **Pluggable Routing via `DtnRoutingBase`** — a clean abstract interface returns an ordered list of `RouteEntry` structs (next-hop EID, CLA name, earliest TX time, confidence). Wire in any routing algorithm — CGR, Epidemic, PROPHET — without touching the BPA core.
- **Multi-CLA Architecture** — attach multiple Convergence Layer Adapters (`UdpCla`, `TcpCla`, `LtpCla`) to the same BPA. The routing module selects the correct one per-route by name.
- **`BundleStore`** — in-memory store with retention constraint tracking. Bundles are only evicted when all constraints (`RC_DISPATCH_PENDING`, `RC_FORWARD_PENDING`, `RC_CUSTODY_ACCEPTED`) are cleared.
- **Statistics API** — `GetBundlesSent()`, `GetBundlesReceived()`, `GetBundlesDelivered()`, `GetBundlesExpired()`, `GetBundlesDropped()`.

## Module Structure

```
src/bundle-protocol/
├── model/
│   ├── bp-agent.{h,cc}           # Core Bundle Protocol Agent (RFC 5050 §5, §6)
│   ├── bp-bundle.{h,cc}          # Bundle data model (primary + payload blocks)
│   ├── bp-header.{h,cc}          # Primary Bundle Block header, flags, SDNVs
│   ├── bp-endpoint-id.{h,cc}     # DTN URI Endpoint Identifier
│   ├── bp-bundle-store.{h,cc}    # In-memory bundle storage with retention constraints
│   ├── bp-routing-base.{h,cc}    # Abstract DtnRoutingBase interface
│   ├── bp-cgr-adapter.{h,cc}     # Pluggable stub/adapter to wire in CGR routing
│   ├── bp-cla.{h,cc}             # Abstract ConvergenceLayerAdapter interface
│   ├── bp-cla-udp.{h,cc}         # UDP CLA
│   ├── bp-cla-tcp.{h,cc}         # TCP CLA
│   └── bp-cla-ltp.{h,cc}         # LTP CLA (stub)
├── helper/
│   └── bp-helper.{h,cc}          # ns-3 helper for quick node setup
├── examples/
│   ├── bp-advanced-topology.cc   # 4-node interplanetary multi-hop DTN example
│   ├── bp-mixed-cla.cc           # UDP-to-TCP DTN gateway bridging example
│   └── bp-custody-expiration.cc  # Custody retention & expiry sweep example
├── doc/
│   ├── 00-reading-order.md
│   ├── 01-overview.md
│   ├── 02-architecture-and-bpa.md
│   ├── 03-bundle-model.md
│   ├── 04-bundle-storage.md
│   ├── 05-routing-and-cgr.md
│   ├── 06-convergence-layers.md
│   ├── 07-simulation-usage.md
│   ├── rfc5050_review.md
│   └── ion_vs_ns3_bp_comparison.md
└── CMakeLists.txt
```

## Usage

### Prerequisites

- [ns-3](https://www.nsnam.org/) (tested on ns-3.46.1)
- C++17 compiler

### Installation

Place this module under `src/bundle-protocol/` in your ns-3 source tree:

```bash
cd ns-3-allinone/ns-3.46.1/src/
git clone https://github.com/Aditya-Rewanshete/ns3-bundle-protocol bundle-protocol
```

Configure and build with examples enabled:

```bash
cd ../../
./ns3 configure --enable-examples
./ns3 build
```

### Running Examples

```bash
# Multi-hop deep space routing (Earth -> Mars -> Jupiter -> Europa)
./ns3 run bp-advanced-topology

# DTN gateway bridging a UDP and TCP subnet
./ns3 run bp-mixed-cla

# Custody transfer retention and bundle expiration sweep
./ns3 run bp-custody-expiration
```

### Basic Script Integration

```cpp
#include "ns3/bundle-protocol-module.h"
using namespace ns3::dtn;

// Create and configure a BPA on a node
Ptr<BpAgent> bpa = CreateObject<BpAgent>();
bpa->SetLocalEid("dtn://mynode/app");
bpa->SetRoutingProtocol(CreateObject<CgrAdapter>());

Ptr<UdpCla> cla = CreateObject<UdpCla>();
cla->SetPort(4556);
bpa->AddCla(cla);

node->AddApplication(bpa);
bpa->SetStartTime(Seconds(0.0));

// Send a bundle
bpa->SendBundle(EndpointId("dtn://dest/app"), Create<Packet>(512), 3600);

// Receive a bundle
bpa->SetReceiveCallback([](const EndpointId& src, const EndpointId& dst, Ptr<Packet> p) {
    std::cout << "Received " << p->GetSize() << " bytes from " << src << std::endl;
});
```

## RFC 5050 Conformance

| Section | Feature | Status |
|---------|---------|--------|
| §5.2 | Bundle creation and transmission | ✅ Implemented |
| §5.3 | Bundle dispatching | ✅ Implemented |
| §5.4 | Bundle forwarding + custody retention | ✅ Implemented |
| §5.5 | Bundle expiry sweep | ✅ Implemented |
| §5.6 | Bundle reception | ✅ Implemented |
| §5.7 | Local delivery | ✅ Implemented |
| §5.10 | Custody transfer | ✅ Implemented |
| §5.13 | Bundle deletion | ✅ Implemented |
| §6    | Administrative records (custody signals) | 🔧 Stub |
| §4    | Bundle fragmentation | 🔧 Partial |

## Related Module

This module is designed to work with the [ns3-cgr](https://github.com/Aditya-Rewanshete/ns3-cgr) Contact Graph Routing module, which provides a production-grade routing engine that plugs into the `DtnRoutingBase` interface.

## License

GNU General Public License v2.0 — consistent with the ns-3 project license.
