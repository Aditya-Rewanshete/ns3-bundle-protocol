# 06 - Convergence Layer Adapters (CLAs)

*Files explained: `bp-cla.h/.cc`, `bp-cla-udp.h/.cc`, `bp-cla-tcp.h/.cc`, `bp-cla-ltp.h/.cc`*

Convergence Layer Adapters map the abstract Delay-Tolerant Network overlay onto physical/simulated bit streams.

## The Abstract Base: `bp-cla.h`

`ConvergenceLayerAdapter` standardizes the socket interface for the `BpAgent`.
- `SendBundle(BundlePtr, EndpointId nextHopEid)`: Converts the EID to an IP/Node, serializes the bundle, and transmits it.
- `NotifySendComplete(BundlePtr, bool success)`: A protected callback the derived CLA must fire to tell the BPA the transmission result.
- `NotifyBundleReceived(BundlePtr)`: Fired upward when the CLA parses a complete bundle from the wire.

---

## 1. UDP CLA (`bp-cla-udp.h/.cc`)
The UDP CLA provides the foundation for connectionless datagram sending. 
- **Initialization**: `StartListening()` creates an `ns3::UdpSocketFactory` socket bound to `Ipv4Address::GetAny()` on port 4556.
- **Serialization format**: See `UdpCla::SerializeBundle()`. Because ns-3 `UdpSocket` has MTU limits and DTN bundles can be large, it prepends a 4-byte Little-Endian integer denoting the Primary Header Size, followed by the header bytes, then a 4-byte LE integer for Payload Size, then the payload. 
- **Sending**: Looks up the `Ipv4Address` of the `nextHopEid` via `m_neighbourTable`, connects a new temporary `UdpSocket`, pushes an `ns3::Packet`, and immediately closes the socket. It is simple, unacknowledged datagram transmission.

---

## 2. TCP CLA (`bp-cla-tcp.h/.cc`)
TCP provides reliable, ordered byte streams. However, byte streams do not naturally preserve message boundaries, meaning the TCP CLA must manually reassemble bundles from fragmented packets.

- **Initialization**: Creates a listening `ns3::TcpSocketFactory` socket. It uses `SetAcceptCallback` to handle incoming TCP handshakes (`HandleConnectionRequest` and `HandleAccept`).
- **Stateful Buffer Parsing**:
  When bytes arrive (`HandleReceive`), it hits the `m_rxState` map, which tracks a custom `RxState` struct per active socket connection.
  1. It pushes all raw bytes into `std::vector<uint8_t> buffer`.
  2. A `while(true)` loop checks if at least 4 bytes exist to read the Little-Endian `totalLen`. 
  3. Once `totalLen` is parsed, it waits until `buffer.size() >= totalLen`.
  4. Only when the *entire* framed bundle is buffered does it call `DeserializeBundle`, pass it up to the `BpAgent`, and erase those bytes from the buffer.
- **Connection-Per-Bundle Mode**: Like UDP, `SendBundle()` opens a new TCP connection, sends the framed bytes, and immediately performs a TCP teardown. This models intermittent connection windows where persistent keep-alives would fail.

---

## 3. LTP CLA (`bp-cla-ltp.h/.cc`)
Licklider Transmission Protocol (RFC 5326) is the bedrock of Deep Space communications, providing half-reliable block fragmentation (Red/Green parts) over massively delayed links.

- **The Decoupled Interface (`LtpServiceInterface`)**:
  ns-3 does not natively have an official LTP model. To prevent the Bundle Protocol from failing to compile without one, `bp-cla-ltp.h` defines a pure virtual `LtpServiceInterface`. The CLA maps EIDs to 64-bit `ltpEngineId`s (a core LTP concept).
- **Stub Mode**:
  If no developer calls `SetLtpService()` to inject a real LTP engine, the CLA safely boots into `m_stubMode = true`.
  When `SendBundle()` is called in Stub mode, it simulates a zero-delay test link: it serializes the bundle, creates an `ns3::Simulator::Schedule` timer for 1 millisecond into the future, and forcefully triggers its own `NotifyBundleReceived()` callback to loop the bundle directly back into the local node, allowing the upper BPA stack to be validated without complex transport mechanics.
