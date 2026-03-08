#include "bp-sdnv.h"
#include "ns3/log.h"
#include <vector>

namespace ns3 {
namespace dtn {

NS_LOG_COMPONENT_DEFINE("BpSdnv");

uint32_t
Sdnv::EncodedSize(uint64_t value)
{
    if (value == 0) return 1;
    uint32_t bits = 0;
    uint64_t tmp = value;
    while (tmp > 0) { bits++; tmp >>= 1; }
    return (bits + 6) / 7;   // ceil(bits/7)
}

uint32_t
Sdnv::Encode(uint64_t value, std::vector<uint8_t>& out)
{
    uint32_t n = EncodedSize(value);
    out.resize(out.size() + n);
    // Fill from the last byte backwards
    uint8_t* p = out.data() + out.size() - 1;
    for (uint32_t i = 0; i < n; i++)
    {
        if (i == 0)
            *p = static_cast<uint8_t>(value & 0x7F);        // MSB=0 (last byte)
        else
            *p = static_cast<uint8_t>((value & 0x7F) | 0x80); // MSB=1
        value >>= 7;
        p--;
    }
    return n;
}

uint32_t
Sdnv::Decode(const uint8_t* buf, uint32_t len, uint64_t& value)
{
    value = 0;
    uint32_t count = 0;
    while (count < len)
    {
        uint8_t byte = buf[count++];
        value = (value << 7) | (byte & 0x7F);
        if ((byte & 0x80) == 0)
            return count;  // MSB=0 means last byte
        if (count >= 10)
        {
            // Would exceed 64-bit max
            NS_LOG_WARN("SDNV exceeds 64-bit maximum");
            return 0;
        }
    }
    NS_LOG_WARN("SDNV truncated");
    return 0;  // ran out of bytes
}

uint32_t
Sdnv::Write(uint64_t value, Buffer::Iterator& i)
{
    std::vector<uint8_t> bytes;
    uint32_t n = Encode(value, bytes);
    for (auto b : bytes) i.WriteU8(b);
    return n;
}

uint32_t
Sdnv::Read(Buffer::Iterator& i, uint64_t& value)
{
    value = 0;
    uint32_t count = 0;
    while (true)
    {
        uint8_t byte = i.ReadU8();
        count++;
        value = (value << 7) | (byte & 0x7F);
        if ((byte & 0x80) == 0)
            return count;
        if (count >= 10)
        {
            NS_LOG_WARN("SDNV exceeds 64-bit maximum during read");
            return 0;
        }
    }
}

} // namespace dtn
} // namespace ns3
