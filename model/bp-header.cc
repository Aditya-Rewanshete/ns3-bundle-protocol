#include "bp-header.h"
#include "bp-sdnv.h"
#include "ns3/log.h"
#include <cstring>
#include <sstream>
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpHeader");
NS_OBJECT_ENSURE_REGISTERED(BpHeader);

TypeId
BpHeader::GetTypeId()
{
    static TypeId tid = TypeId("ns3::dtn::BpHeader")
        .SetParent<Header>()
        .SetGroupName("BundleProtocol")
        .AddConstructor<BpHeader>();
    return tid;
}

TypeId
BpHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

BpHeader::BpHeader()
    : m_destination(EndpointId::Null()),
      m_source(EndpointId::Null()),
      m_reportTo(EndpointId::Null()),
      m_custodian(EndpointId::Null())
{}

// ─── Dictionary helpers ───────────────────────────────────────────────────────

std::vector<uint8_t>
BpHeader::BuildDictionary(DictEntry& dest, DictEntry& src,
                           DictEntry& rpt,  DictEntry& cust) const
{
    std::vector<uint8_t> dict;

    auto appendStr = [&](const std::string& s) -> uint64_t {
        uint64_t off = dict.size();
        for (char c : s) dict.push_back(static_cast<uint8_t>(c));
        dict.push_back(0);   // null terminator
        return off;
    };

    // We use a simple approach: always append each scheme/ssp.
    // A production implementation would de-duplicate shared strings.
    dest.schemeOff = appendStr(m_destination.GetScheme());
    dest.sspOff    = appendStr(m_destination.GetSsp());
    src.schemeOff  = appendStr(m_source.GetScheme());
    src.sspOff     = appendStr(m_source.GetSsp());
    rpt.schemeOff  = appendStr(m_reportTo.GetScheme());
    rpt.sspOff     = appendStr(m_reportTo.GetSsp());
    cust.schemeOff = appendStr(m_custodian.GetScheme());
    cust.sspOff    = appendStr(m_custodian.GetSsp());

    return dict;
}

EndpointId
BpHeader::ParseFromDict(const std::vector<uint8_t>& dict,
                        uint64_t schemeOff, uint64_t sspOff)
{
    auto readStr = [&](uint64_t off) -> std::string {
        std::string s;
        while (off < dict.size() && dict[off] != 0)
            s += static_cast<char>(dict[off++]);
        return s;
    };
    return EndpointId(readStr(schemeOff), readStr(sspOff));
}

// ─── GetSerializedSize ────────────────────────────────────────────────────────

uint32_t
BpHeader::GetSerializedSize() const
{
    DictEntry dest, src, rpt, cust;
    auto dict = BuildDictionary(dest, src, rpt, cust);

    uint32_t size = 1;                               // version byte
    size += Sdnv::EncodedSize(m_procFlags);          // proc flags
    // We'll compute inner size separately for Block Length SDNV
    uint32_t inner = 0;
    inner += Sdnv::EncodedSize(dest.schemeOff);
    inner += Sdnv::EncodedSize(dest.sspOff);
    inner += Sdnv::EncodedSize(src.schemeOff);
    inner += Sdnv::EncodedSize(src.sspOff);
    inner += Sdnv::EncodedSize(rpt.schemeOff);
    inner += Sdnv::EncodedSize(rpt.sspOff);
    inner += Sdnv::EncodedSize(cust.schemeOff);
    inner += Sdnv::EncodedSize(cust.sspOff);
    inner += Sdnv::EncodedSize(m_creationTime);
    inner += Sdnv::EncodedSize(m_creationSeqNo);
    inner += Sdnv::EncodedSize(m_lifetime);
    inner += Sdnv::EncodedSize(static_cast<uint64_t>(dict.size()));
    inner += static_cast<uint32_t>(dict.size());
    if (HasFlag(BpFlags::IS_FRAGMENT))
    {
        inner += Sdnv::EncodedSize(m_fragmentOffset);
        inner += Sdnv::EncodedSize(m_totalAduLength);
    }
    size += Sdnv::EncodedSize(inner);
    size += inner;
    return size;
}

// ─── Serialize ────────────────────────────────────────────────────────────────

void
BpHeader::Serialize(Buffer::Iterator start) const
{
    Buffer::Iterator i = start;

    DictEntry dest, src, rpt, cust;
    auto dict = BuildDictionary(dest, src, rpt, cust);

    // Compute block length (everything after the block-length field itself)
    uint32_t inner = 0;
    inner += Sdnv::EncodedSize(dest.schemeOff);
    inner += Sdnv::EncodedSize(dest.sspOff);
    inner += Sdnv::EncodedSize(src.schemeOff);
    inner += Sdnv::EncodedSize(src.sspOff);
    inner += Sdnv::EncodedSize(rpt.schemeOff);
    inner += Sdnv::EncodedSize(rpt.sspOff);
    inner += Sdnv::EncodedSize(cust.schemeOff);
    inner += Sdnv::EncodedSize(cust.sspOff);
    inner += Sdnv::EncodedSize(m_creationTime);
    inner += Sdnv::EncodedSize(m_creationSeqNo);
    inner += Sdnv::EncodedSize(m_lifetime);
    inner += Sdnv::EncodedSize(static_cast<uint64_t>(dict.size()));
    inner += static_cast<uint32_t>(dict.size());
    if (HasFlag(BpFlags::IS_FRAGMENT))
    {
        inner += Sdnv::EncodedSize(m_fragmentOffset);
        inner += Sdnv::EncodedSize(m_totalAduLength);
    }

    i.WriteU8(m_version);
    Sdnv::Write(m_procFlags,   i);
    Sdnv::Write(inner,         i);
    Sdnv::Write(dest.schemeOff, i);
    Sdnv::Write(dest.sspOff,    i);
    Sdnv::Write(src.schemeOff,  i);
    Sdnv::Write(src.sspOff,     i);
    Sdnv::Write(rpt.schemeOff,  i);
    Sdnv::Write(rpt.sspOff,     i);
    Sdnv::Write(cust.schemeOff, i);
    Sdnv::Write(cust.sspOff,    i);
    Sdnv::Write(m_creationTime, i);
    Sdnv::Write(m_creationSeqNo, i);
    Sdnv::Write(m_lifetime,     i);
    Sdnv::Write(static_cast<uint64_t>(dict.size()), i);
    for (uint8_t b : dict) i.WriteU8(b);
    if (HasFlag(BpFlags::IS_FRAGMENT))
    {
        Sdnv::Write(m_fragmentOffset, i);
        Sdnv::Write(m_totalAduLength, i);
    }
}

// ─── Deserialize ─────────────────────────────────────────────────────────────

uint32_t
BpHeader::Deserialize(Buffer::Iterator start)
{
    Buffer::Iterator i = start;

    m_version = i.ReadU8();

    uint64_t flags = 0;
    Sdnv::Read(i, flags);
    m_procFlags = static_cast<uint32_t>(flags);

    uint64_t blockLen = 0;
    Sdnv::Read(i, blockLen);

    uint64_t destSchemeOff, destSspOff;
    uint64_t srcSchemeOff,  srcSspOff;
    uint64_t rptSchemeOff,  rptSspOff;
    uint64_t custSchemeOff, custSspOff;
    Sdnv::Read(i, destSchemeOff);
    Sdnv::Read(i, destSspOff);
    Sdnv::Read(i, srcSchemeOff);
    Sdnv::Read(i, srcSspOff);
    Sdnv::Read(i, rptSchemeOff);
    Sdnv::Read(i, rptSspOff);
    Sdnv::Read(i, custSchemeOff);
    Sdnv::Read(i, custSspOff);

    Sdnv::Read(i, m_creationTime);
    Sdnv::Read(i, m_creationSeqNo);
    Sdnv::Read(i, m_lifetime);

    uint64_t dictLen = 0;
    Sdnv::Read(i, dictLen);
    std::vector<uint8_t> dict(dictLen);
    for (uint64_t b = 0; b < dictLen; b++) dict[b] = i.ReadU8();

    m_destination = ParseFromDict(dict, destSchemeOff, destSspOff);
    m_source      = ParseFromDict(dict, srcSchemeOff,  srcSspOff);
    m_reportTo    = ParseFromDict(dict, rptSchemeOff,  rptSspOff);
    m_custodian   = ParseFromDict(dict, custSchemeOff, custSspOff);

    if (HasFlag(BpFlags::IS_FRAGMENT))
    {
        Sdnv::Read(i, m_fragmentOffset);
        Sdnv::Read(i, m_totalAduLength);
    }

    return i.GetDistanceFrom(start);
}

// ─── Print ────────────────────────────────────────────────────────────────────

void
BpHeader::Print(std::ostream& os) const
{
    os << "BpPrimaryBlock{"
       << " ver=" << (int)m_version
       << " flags=0x" << std::hex << m_procFlags << std::dec
       << " dst=" << m_destination
       << " src=" << m_source
       << " reportTo=" << m_reportTo
       << " custodian=" << m_custodian
       << " ts=(" << m_creationTime << "," << m_creationSeqNo << ")"
       << " lifetime=" << m_lifetime
       << " }";
}

// ─── IsSameBundle ─────────────────────────────────────────────────────────────

bool
BpHeader::IsSameBundle(const BpHeader& other) const
{
    if (m_source       != other.m_source)       return false;
    if (m_creationTime != other.m_creationTime) return false;
    if (m_creationSeqNo != other.m_creationSeqNo) return false;
    if (HasFlag(BpFlags::IS_FRAGMENT) && other.HasFlag(BpFlags::IS_FRAGMENT))
    {
        if (m_fragmentOffset != other.m_fragmentOffset) return false;
        if (m_totalAduLength != other.m_totalAduLength) return false;
    }
    return true;
}

} // namespace dtn
} // namespace ns3
