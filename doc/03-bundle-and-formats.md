# 03 - Bundle Memory Model and Data Formats

*Files explained: `bp-bundle.h/.cc`, `bp-header.h/.cc`, `bp-endpoint-id.h/.cc`, `bp-sdnv.h/.cc`*

Delay-Tolerant Networking revolves around moving massive, structurally complex messages ("bundles") across links. The code strictly mirrors the formats specified in RFC 5050.

## 1. SDNV Encoding (`bp-sdnv.cc`)
RFC 5050 utilizes **Self-Delimiting Numeric Values (SDNV)** for all variable-length integers to compress space.
An SDNV splits a 64-bit integer into 7-bit chunks. It packs these into bytes, where the Most Significant Bit (MSB) acts as a flag: `1` means "more bytes follow", `0` means "this is the last byte".

- **`Sdnv::EncodedSize(uint64_t value)`**: Calculates how many bytes an integer will take by determining the highest set bit and dividing by 7.
- **`Sdnv::Encode(value, out_vector)`**: Iterates backwards. The last byte gets `value & 0x7F`. Preceding bytes get `(value & 0x7F) | 0x80`.
- **`Sdnv::Decode(buf, len, value)`**: Restores the `uint64_t` by shifting `value << 7` and bitwise-ORing `byte & 0x7F` until it hits a byte where `(byte & 0x80) == 0`.

## 2. The Endpoint Identifier (`bp-endpoint-id.cc`)
An `EndpointId` represents a URI (like `dtn://node1/app`).
- The parser (`EndpointId(const std::string& uri)`) breaks the string strictly at the first colon `:` into `m_scheme` (`"dtn"`) and `m_ssp` (Scheme-Specific Part, `"//node1/app"`).
- It provides `operator==` and `operator<`, allowing `EndpointId` to be easily used as keys in `std::map`.

## 3. The On-The-Wire Primary Block (`bp-header.cc`)
`BpHeader` implements `ns3::Header`, which requires providing `GetSerializedSize()`, `Serialize()`, and `Deserialize()`. This precisely models RFC 5050 Section 4.5.1.

### The Dictionary Serialization
RFC 5050 compresses EID space by writing all unique Scheme and SSP strings consecutively into a "Dictionary" byte array separated by null-terminators (`\0`). Then, references to Endpoint IDs just use integer SDNV offsets into this dictionary array.
- Look at `BpHeader::BuildDictionary()`. It manually crafts a `std::vector<uint8_t>` containing the strings for `Destination`, `Source`, `ReportTo`, and `Custodian`. It returns the SDNV offsets inside the `DictEntry` struct.
- In `Serialize()`, the header writes:
  1. Version `(uint8_t)` -> `0x06`
  2. Processing Control Flags `(SDNV)` -> e.g., Bit 4 = Dest is Singleton
  3. Total Block Length `(SDNV)` -> Calculated dynamically
  4. 8 Dictionary Offsets `(SDNVs)` -> DestScheme, DestSSP, SrcScheme, SrcSSP, etc.
  5. Creation Time and Sequence Num `(SDNVs)`
  6. Lifetime `(SDNV)`
  7. Dictionary Length & Raw Array Bytes

## 4. The In-Memory Bundle (`bp-bundle.cc`)
`Bundle` is the local container (usually passed via `std::shared_ptr` as `BundlePtr`) holding the parsed payload, header, and specific local metadata.

### Identity Keys for Deduplication
RFC 5050 dictates that a bundle is uniquely identified by its Source EID, Creation Time, Sequence Number, and (if a fragment) its offset and length.
- **`Bundle::GetIdentityKey()`**: Constructs a `;`-delimited `std::string` (e.g., `"dtn://node1/app;86400;1"`). This key is used vigorously by the `BundleStore` to prevent duplicate processing.

### Retention Constraints `m_constraints` (RFC 5050 §3.1)
Stored as an 8-bit bitmask (`uint8_t m_constraints`). A simple `|=` adds a constraint, `&= ~` removes one.
- `RC_DISPATCH_PENDING` (0x01): The bundle is waiting in `DoDispatch()`.
- `RC_FORWARD_PENDING` (0x02): The bundle is queuing for a CLA.
- `RC_CUSTODY_ACCEPTED` (0x04): We are legally bound to hold this bundle until another node successfully takes custody of it.

### Meta Data
It tracks `nextHopNodeId` and `nextHopEid` provided by the routing engine, ensuring that when the CLA finally fires up, it knows exactly where to physically address the packet.
