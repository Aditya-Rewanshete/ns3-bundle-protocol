#ifndef BP_SDNV_H
#define BP_SDNV_H

/**
 * \file bp-sdnv.h
 * \brief Self-Delimiting Numeric Value (SDNV) encoder/decoder.
 *
 * RFC 5050 §4.1: An SDNV is a numeric value encoded in N octets where
 * the last octet has its MSB set to 0 and every other octet has its MSB
 * set to 1. The value is the unsigned binary number formed by
 * concatenating the 7 LSBs of each octet.
 */

#include "ns3/buffer.h"
#include <cstdint>
#include <vector>

namespace ns3 {
namespace dtn {

class Sdnv
{
public:
    /**
     * \brief Encode a 64-bit value into SDNV bytes.
     * \param value  The value to encode.
     * \param out    Output vector; SDNV bytes are appended.
     * \return Number of bytes written.
     */
    static uint32_t Encode(uint64_t value, std::vector<uint8_t>& out);

    /**
     * \brief Decode an SDNV from a raw byte pointer.
     * \param buf    Pointer to the first byte of the SDNV.
     * \param len    Number of bytes available in buf.
     * \param value  Output: decoded value.
     * \return Number of bytes consumed, or 0 on error.
     */
    static uint32_t Decode(const uint8_t* buf, uint32_t len, uint64_t& value);

    /**
     * \brief Return the encoded size of a value without encoding it.
     */
    static uint32_t EncodedSize(uint64_t value);

    /**
     * \brief Write an SDNV into a Buffer::Iterator.
     * \return Number of bytes written.
     */
    static uint32_t Write(uint64_t value, Buffer::Iterator& i);

    /**
     * \brief Read an SDNV from a Buffer::Iterator.
     * \param i      Iterator positioned at first SDNV byte (advanced on success).
     * \param value  Output: decoded value.
     * \return Number of bytes consumed, or 0 on error.
     */
    static uint32_t Read(Buffer::Iterator& i, uint64_t& value);
};

} // namespace dtn
} // namespace ns3

#endif // BP_SDNV_H
