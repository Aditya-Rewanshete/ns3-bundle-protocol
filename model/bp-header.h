#ifndef BP_HEADER_H
#define BP_HEADER_H

/**
 * \file bp-header.h
 * \brief RFC 5050 Primary Bundle Block as an ns3::Header.
 *
 * Implements serialization/deserialization of the primary bundle block
 * defined in RFC 5050 §4.5.1 using SDNV encoding.
 *
 * Bundle Processing Control Flags (§4.2) are also defined here.
 */

#include "bp-endpoint-id.h"
#include "ns3/header.h"
#include <cstdint>
#include <vector>

namespace ns3 {
namespace dtn {

// ── Bundle Processing Control Flags (RFC 5050 §4.2) ─────────────────────────
namespace BpFlags {
    // General flags (bits 0-6)
    constexpr uint32_t IS_FRAGMENT          = (1 << 0);
    constexpr uint32_t IS_ADMIN_RECORD      = (1 << 1);
    constexpr uint32_t NO_FRAGMENT          = (1 << 2);
    constexpr uint32_t CUSTODY_REQUESTED    = (1 << 3);
    constexpr uint32_t DEST_IS_SINGLETON    = (1 << 4);
    constexpr uint32_t ACK_REQUESTED        = (1 << 5);

    // Priority (bits 7-8)
    constexpr uint32_t PRIORITY_BULK        = (0 << 7);
    constexpr uint32_t PRIORITY_NORMAL      = (1 << 7);
    constexpr uint32_t PRIORITY_EXPEDITED   = (2 << 7);

    // Status report request flags (bits 14-18)
    constexpr uint32_t REQ_REPORT_RECEPTION  = (1 << 14);
    constexpr uint32_t REQ_REPORT_CUSTODY    = (1 << 15);
    constexpr uint32_t REQ_REPORT_FORWARDING = (1 << 16);
    constexpr uint32_t REQ_REPORT_DELIVERY   = (1 << 17);
    constexpr uint32_t REQ_REPORT_DELETION   = (1 << 18);
} // namespace BpFlags

// ── Block Processing Control Flags (RFC 5050 §4.3) ──────────────────────────
namespace BlockFlags {
    constexpr uint8_t REPLICATE_IN_FRAGMENT  = (1 << 0);
    constexpr uint8_t REPORT_IF_UNPROCESSED  = (1 << 1);
    constexpr uint8_t DELETE_IF_UNPROCESSED  = (1 << 2);
    constexpr uint8_t LAST_BLOCK             = (1 << 3);
    constexpr uint8_t DISCARD_IF_UNPROCESSED = (1 << 4);
    constexpr uint8_t FORWARDED_UNPROCESSED  = (1 << 5);
    constexpr uint8_t EID_REFERENCE_PRESENT  = (1 << 6);
} // namespace BlockFlags

/**
 * \class BpHeader
 * \brief Primary bundle block (RFC 5050 §4.5.1).
 *
 * This is the first block of every bundle and contains routing metadata.
 * All variable-length numeric fields use SDNV encoding.
 */
class BpHeader : public Header
{
public:
    static TypeId GetTypeId();
    TypeId GetInstanceTypeId() const override;

    BpHeader();
    ~BpHeader() override = default;

    // ── Serialization ────────────────────────────────────────────────────────
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    uint32_t GetSerializedSize() const override;
    void Print(std::ostream& os) const override;

    // ── Version ──────────────────────────────────────────────────────────────
    /** RFC 5050 defines version 0x06. */
    void     SetVersion(uint8_t v)  { m_version = v; }
    uint8_t  GetVersion()     const { return m_version; }

    // ── Processing Control Flags ─────────────────────────────────────────────
    void     SetProcFlags(uint32_t f) { m_procFlags = f; }
    uint32_t GetProcFlags()     const { return m_procFlags; }
    void     SetFlag(uint32_t flag)   { m_procFlags |=  flag; }
    void     ClearFlag(uint32_t flag) { m_procFlags &= ~flag; }
    bool     HasFlag(uint32_t flag)   const { return (m_procFlags & flag) != 0; }

    // ── Endpoint IDs ─────────────────────────────────────────────────────────
    void            SetDestination(const EndpointId& eid)  { m_destination  = eid; }
    void            SetSource(const EndpointId& eid)       { m_source       = eid; }
    void            SetReportTo(const EndpointId& eid)     { m_reportTo     = eid; }
    void            SetCustodian(const EndpointId& eid)    { m_custodian    = eid; }

    const EndpointId& GetDestination() const { return m_destination; }
    const EndpointId& GetSource()      const { return m_source;      }
    const EndpointId& GetReportTo()    const { return m_reportTo;    }
    const EndpointId& GetCustodian()   const { return m_custodian;   }

    // ── Creation Timestamp ───────────────────────────────────────────────────
    /**
     * Seconds since 2000-01-01 00:00:00 UTC (DTN epoch), per RFC 5050 §4.5.1.
     */
    void     SetCreationTimestamp(uint64_t seconds, uint64_t seqNo)
             { m_creationTime = seconds; m_creationSeqNo = seqNo; }
    uint64_t GetCreationTime()  const { return m_creationTime;  }
    uint64_t GetCreationSeqNo() const { return m_creationSeqNo; }

    // ── Lifetime ─────────────────────────────────────────────────────────────
    /** Seconds after creation time at which this bundle expires. */
    void     SetLifetime(uint64_t seconds) { m_lifetime = seconds; }
    uint64_t GetLifetime() const           { return m_lifetime;    }

    // ── Fragmentation ────────────────────────────────────────────────────────
    void     SetFragmentOffset(uint64_t offset) { m_fragmentOffset = offset; }
    void     SetTotalAduLength(uint64_t length) { m_totalAduLength = length; }
    uint64_t GetFragmentOffset() const          { return m_fragmentOffset;   }
    uint64_t GetTotalAduLength() const          { return m_totalAduLength;   }

    // ── Bundle Identity Helpers ───────────────────────────────────────────────
    /**
     * \brief Two bundles are the same if they share source EID, creation
     * timestamp (time + seqno), and (if fragments) fragment offset + ADU length.
     * RFC 5050 §4.5.1.
     */
    bool IsSameBundle(const BpHeader& other) const;

private:
    /**
     * \brief Serialize a null-terminated string pair into the dictionary
     * and return (schemeOffset, sspOffset) relative to dictStart.
     */
    struct DictEntry { uint64_t schemeOff; uint64_t sspOff; };

    // Build dictionary from the four endpoint IDs and return serialized bytes.
    std::vector<uint8_t> BuildDictionary(DictEntry& dest, DictEntry& src,
                                          DictEntry& rpt,  DictEntry& cust) const;

    // Parse an endpoint ID from the dictionary.
    static EndpointId ParseFromDict(const std::vector<uint8_t>& dict,
                                    uint64_t schemeOff, uint64_t sspOff);

    uint8_t    m_version        {6};
    uint32_t   m_procFlags      {BpFlags::DEST_IS_SINGLETON};
    EndpointId m_destination;
    EndpointId m_source;
    EndpointId m_reportTo;
    EndpointId m_custodian;
    uint64_t   m_creationTime   {0};
    uint64_t   m_creationSeqNo  {0};
    uint64_t   m_lifetime       {3600};   // 1 hour default
    uint64_t   m_fragmentOffset {0};
    uint64_t   m_totalAduLength {0};
};

} // namespace dtn
} // namespace ns3

#endif // BP_HEADER_H
