# Bundle Protocol Documentation: Overview & Reading Order

Welcome to the comprehensive internal documentation for the `src/bundle-protocol` ns-3 module. This set of documents is designed to take a new developer from knowing zero about the module to fully understanding the C++ architecture, design decisions, and how every piece of code fits together.

## What is this module?

This module implements the **Delay-Tolerant Networking (DTN) Bundle Protocol** as defined in [RFC 5050](https://datatracker.ietf.org/doc/html/rfc5050). It provides an overlay network layer (sitting on top of transport layers like UDP/TCP or using specialized protocols like LTP) to route messages ("bundles") across networks experiencing frequent partitions, high delays, or varying error rates.

## Reading Order

To fully grasp what the developer has built, please read the documentation files in the following order:

1. **`01-overview-and-reading-order.md`** (This file) - High-level introduction.
2. **`02-architecture-and-bpa.md`** - Details the core `BpAgent` class (`bp-agent.h`/`.cc`), which is the brain that glues all other components together.
3. **`03-bundle-and-formats.md`** - Explains the memory structures (`bp-bundle.h`, `bp-header.h`, `bp-endpoint-id.h`) and SDNV encoders (`bp-sdnv.h`) used to represent and serialize bundles.
4. **`04-bundle-storage.md`** - Deep dive into how bundles are buffered and managed locally (`bp-bundle-store.h`).
5. **`05-routing-and-cgr.md`** - Explains the routing abstraction (`bp-routing-base.h`) and how your Contact Graph Routing logic interfaces with it (`bp-cgr-adapter.h`).
6. **`06-convergence-layers.md`** - Explains how bundles are sent over the wire using `ConvergenceLayerAdapter` (`bp-cla.h` and specific implementations like `bp-cla-udp.h`).
7. **`bundle-protocol-usage.md`** - (Already created) The user-facing guide showing how to write a simulation script using this module.

Once you have progressed through these documents, you will have touched every piece of code in the directory and will understand *how* they collaborate to provide a complete DTN simulation environment.
