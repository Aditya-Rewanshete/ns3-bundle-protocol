#ifndef BP_BUNDLE_H
#define BP_BUNDLE_H

/**
 * \file bp-bundle.h
 * \brief Complete in-memory bundle representation.
 *
 * A Bundle wraps the primary block header, the payload, and any
 * extension blocks. It also tracks RFC 5050 retention constraints
 * and custody state.
 */

#include "bp-header.h"
#include "ns3/packet.h"
#include "ns3/nstime.h"
#include <cstdint>
#include <memory>
#include <string>

namespace ns3 {
namespace dtn {

// ── Retention Constraints (RFC 5050 §3.1) ────────────────────────────────────
enum RetentionConstraint : uint8_t
{
    RC_NONE              = 0,
    RC_DISPATCH_PENDING  = (1 << 0),
    RC_FORWARD_PENDING   = (1 << 1),
    RC_CUSTODY_ACCEPTED  = (1 << 2),
    RC_REASSEMBLY_PENDING= (1 << 3),
};

// ── Bundle ────────────────────────────────────────────────────────────────────

class Bundle
{
public:
    Bundle();
    ~Bundle() = default;

    // ── Primary block ─────────────────────────────────────────────────────────
    BpHeader&       GetPrimaryHeader()       { return m_primaryHeader; }
    const BpHeader& GetPrimaryHeader() const { return m_primaryHeader; }

    // ── Payload ───────────────────────────────────────────────────────────────
    void                    SetPayload(ns3::Ptr<Packet> payload) { m_payload = payload; }
    ns3::Ptr<Packet>        GetPayload()       { return m_payload; }
    ns3::Ptr<const Packet>  GetPayload() const { return m_payload; }
    uint32_t                GetPayloadSize()  const;

    // ── Convenience accessors (delegate to primary header) ────────────────────
    EndpointId GetDestination() const { return m_primaryHeader.GetDestination(); }
    EndpointId GetSource()      const { return m_primaryHeader.GetSource();      }
    uint64_t   GetCreationTime()  const { return m_primaryHeader.GetCreationTime(); }
    uint64_t   GetCreationSeqNo() const { return m_primaryHeader.GetCreationSeqNo(); }
    uint64_t   GetLifetime()      const { return m_primaryHeader.GetLifetime(); }

    // ── Retention constraints ─────────────────────────────────────────────────
    void AddConstraint(RetentionConstraint c)    { m_constraints |= c; }
    void RemoveConstraint(RetentionConstraint c) { m_constraints &= ~c; }
    bool HasConstraint(RetentionConstraint c) const
         { return (m_constraints & c) != 0; }
    bool HasAnyConstraint() const { return m_constraints != RC_NONE; }

    // ── Expiry ────────────────────────────────────────────────────────────────
    /**
     * \brief Returns true if the bundle has expired relative to sim time.
     * \param nowDtnSeconds  Current time in DTN epoch seconds (seconds since 2000).
     */
    bool IsExpired(uint64_t nowDtnSeconds) const;

    // ── Identity ──────────────────────────────────────────────────────────────
    /**
     * \brief A string key uniquely identifying this bundle for deduplication.
     * Format: "<srcEID>;<creationTime>;<seqNo>[;<fragOffset>;<aduLen>]"
     */
    std::string GetIdentityKey() const;

    bool IsSameBundle(const Bundle& other) const
    {
        return m_primaryHeader.IsSameBundle(other.m_primaryHeader);
    }

    // ── Forwarding metadata (not serialized on wire) ──────────────────────────
    /** Node ID of the next hop chosen by CGR/routing. -1 = not yet decided. */
    int32_t    nextHopNodeId    {-1};
    /** EID of next-hop endpoint. */
    EndpointId nextHopEid;
    /** Number of forwarding attempts so far. */
    uint32_t   forwardAttempts  {0};
    /** Simulation time at which this bundle was received/created locally. */
    Time       receivedAt;

private:
    BpHeader         m_primaryHeader;
    ns3::Ptr<Packet> m_payload;
    uint8_t          m_constraints   {RC_NONE};
};

/** Shared pointer type for Bundle objects. Use BundlePtr everywhere. */
using BundlePtr = std::shared_ptr<Bundle>;

/** Factory helper — creates a new empty Bundle wrapped in a BundlePtr. */
inline BundlePtr MakeBundle() { return std::make_shared<Bundle>(); }

} // namespace dtn
} // namespace ns3

#endif // BP_BUNDLE_H
