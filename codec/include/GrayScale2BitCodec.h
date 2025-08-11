#ifndef GRAYSCALE2BITCODEC_H
#define GRAYSCALE2BITCODEC_H

#include <vector>
#include <cstdint>
#include <string>
#include "ICodec.h"

struct RawImageView
{
    int width  = 0;
    int height = 0;
    const unsigned char* data = nullptr;
};

class GrayScale2BitCodec : public ICodec<RawImageView, std::vector<uint8_t>>
{
public:
    GrayScale2BitCodec() = default;

    [[nodiscard]] std::vector<uint8_t> encode(const RawImageView& a_img) const override;
    [[nodiscard]] RawImageView decode(const std::vector<uint8_t>& a_blob) const override;

    void saveToFile(const std::string& a_path, const std::vector<uint8_t>& a_buf) const;
    std::vector<uint8_t> loadFromFile(const std::string& a_path) const;

private:
    static void validateImage(const RawImageView& a_img);

    template <class T>
    static void putLE(std::vector<uint8_t>& out, T v);
    template <class T>
    static T getLE(const uint8_t* p);

    class BitWriter
    {
    public:
        void writeBit(uint32_t a_bit);
        void writeBits(uint32_t a_value, int a_nbits);
        void writeByte(uint8_t a_value);
        const std::vector<uint8_t>& bytes() const { return m_bytes; }
    private:
        std::vector<uint8_t> m_bytes;
        int m_bitPos = 0;
    };

    class BitReader
    {
    public:
        BitReader(const uint8_t* p, size_t n) : m_data(p), m_size(n) {}
        uint32_t readBit();
        uint32_t readBits(int a_nbits);
    private:
        const uint8_t* m_data;
        size_t m_size;
        size_t m_byte_idx = 0;
        int m_bit_pos = 0;
    };
};

#endif // GRAYSCALE2BITCODEC_H
