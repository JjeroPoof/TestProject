#include "GrayScale2BitCodec.h"

#include <cstring>
#include <fstream>
#include <stdexcept>

std::vector<uint8_t> GrayScale2BitCodec::encode(const RawImageView &a_img) const
{
    validateImage(a_img);

    const int W  = a_img.width;
    const int H  = a_img.height;
    const int W4 = ((W + 3) / 4) * 4;

    std::vector<uint8_t> rowIndex((H + 7) / 8, 0);
    BitWriter writer;

    uint8_t quad[4];

    for (int y = 0; y < H; ++y)
    {
        const uint8_t* row = a_img.data + y * W;

        bool empty = true;
        for (int x = 0; x < W; ++x)
        {
            if (row[x] != 0xFF) { empty = false; break; }
        }
        if (empty)
        {
            rowIndex[y >> 3] |= uint8_t(1u << (y & 7));
            continue;
        }

        for (int x = 0; x < W4; x += 4)
        {
            for (int i = 0; i < 4; ++i)
            {
                int xi = x + i;
                quad[i] = (xi < W) ? row[xi] : 0xFF;
            }

            const bool allFF = (quad[0] == 0xFF && quad[1] == 0xFF && quad[2] == 0xFF && quad[3] == 0xFF);
            const bool all00 = (quad[0] == 0x00 && quad[1] == 0x00 && quad[2] == 0x00 && quad[3] == 0x00);

            if (allFF)
            {
                writer.writeBit(0);                     // '0'
            }
            else if (all00)
            {
                writer.writeBit(1); writer.writeBit(0); // '10'
            }
            else
            {
                writer.writeBit(1); writer.writeBit(1); // '11'
                writer.writeByte(quad[0]);
                writer.writeByte(quad[1]);
                writer.writeByte(quad[2]);
                writer.writeByte(quad[3]);
            }
        }
    }

    std::vector<uint8_t> out;
    const char magic[4] = {'B','4','C','H'};
    out.insert(out.end(), magic, magic + 4);
    putLE<uint16_t>(out, 1);
    putLE<uint32_t>(out, static_cast<uint32_t>(W));
    putLE<uint32_t>(out, static_cast<uint32_t>(H));

    out.insert(out.end(), rowIndex.begin(), rowIndex.end());
    const auto& stream = writer.bytes();
    out.insert(out.end(), stream.begin(), stream.end());
    return out;
}

RawImageView GrayScale2BitCodec::decode(const std::vector<uint8_t> &a_blob) const
{
    if (a_blob.size() < 4 + 2 + 4 + 4) throw std::runtime_error("bad header");

    size_t off = 0;
    auto rd = [&](size_t n)
    {
        if (off+n>a_blob.size()) throw std::runtime_error("truncated");
        const uint8_t* p=&a_blob[off]; off+=n; return p;
    };

    const uint8_t* mg = rd(4);
    if (!(mg[0]=='B' && mg[1]=='4' && mg[2]=='C' && mg[3]=='H')) throw std::runtime_error("bad magic");
    uint16_t version = getLE<uint16_t>(rd(2));
    if (version != 1) throw std::runtime_error("unsupported version");
    uint32_t W = getLE<uint32_t>(rd(4));
    uint32_t H = getLE<uint32_t>(rd(4));
    const uint32_t W4 = ((W + 3) / 4) * 4;

    const size_t rowIndexBytes = (H + 7) / 8;
    const uint8_t* rowIndex = rd(rowIndexBytes);

    const uint8_t* streamPtr = &a_blob[off];
    const size_t   streamLen = a_blob.size() - off;
    BitReader br(streamPtr, streamLen);

    std::vector<uint8_t> img(static_cast<size_t>(W) * static_cast<size_t>(H), 0xFF);

    uint8_t quad[4];

    for (uint32_t y = 0; y < H; ++y)
    {
        const bool empty = ((rowIndex[y >> 3] >> (y & 7)) & 1u) != 0;
        uint8_t* row = &img[static_cast<size_t>(y) * W];

        if (empty)
        {
            std::fill(row, row + W, 0xFF);
            continue;
        }

        uint32_t written = 0;
        while (written < W4)
        {
            uint32_t b0 = br.readBit();
            if (b0 == 0)
            {
                quad[0] = quad[1] = quad[2] = quad[3] = 0xFF;      // '0'
            }
            else
            {
                uint32_t b1 = br.readBit();
                if (b1 == 0)
                {
                    quad[0] = quad[1] = quad[2] = quad[3] = 0x00;  // '10'
                }
                else
                {
                    quad[0] = static_cast<uint8_t>(br.readBits(8)); // '11' + 4 байти
                    quad[1] = static_cast<uint8_t>(br.readBits(8));
                    quad[2] = static_cast<uint8_t>(br.readBits(8));
                    quad[3] = static_cast<uint8_t>(br.readBits(8));
                }
            }

            for (int i = 0; i < 4; ++i)
            {
                uint32_t x = written + i;
                if (x < W) row[x] = quad[i];
            }
            written += 4;
        }
    }

    unsigned char* buf = new unsigned char[img.size()];
    std::memcpy(buf, img.data(), img.size());

    return RawImageView{static_cast<int>(W), static_cast<int>(H), buf};
}

void GrayScale2BitCodec::saveToFile(const std::string &a_path, const std::vector<uint8_t> &a_buf) const
{
    std::ofstream f(a_path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open file for write");
    f.write(reinterpret_cast<const char*>(a_buf.data()), static_cast<std::streamsize>(a_buf.size()));
    if (!f) throw std::runtime_error("write failed");
}

std::vector<uint8_t> GrayScale2BitCodec::loadFromFile(const std::string &a_path) const
{
    std::ifstream f(a_path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open file for read");
    f.seekg(0, std::ios::end);
    std::streamoff sz = f.tellg();
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    f.read(reinterpret_cast<char*>(buf.data()), sz);
    if (!f) throw std::runtime_error("read failed");
    return buf;
}

void GrayScale2BitCodec::validateImage(const RawImageView &a_img)
{
    if (a_img.width <= 0 || a_img.height <= 0 || !a_img.data)
        throw std::invalid_argument("invalid image");
}

template<class T>
void GrayScale2BitCodec::putLE(std::vector<uint8_t> &out, T v)
{
    for (size_t i = 0; i < sizeof(T); ++i)
        out.push_back(static_cast<uint8_t>((static_cast<uint64_t>(v) >> (8*i)) & 0xFF));
}

template<class T>
T GrayScale2BitCodec::getLE(const uint8_t *p)
{
    uint64_t v = 0;
    for (size_t i = 0; i < sizeof(T); ++i) v |= (uint64_t(p[i]) << (8*i));
    return static_cast<T>(v);
}

void GrayScale2BitCodec::BitWriter::writeBit(uint32_t a_bit)
{
    if (a_bit & ~1u) throw std::logic_error("bit must be 0/1");
    if (m_bitPos == 0) m_bytes.push_back(0);
    m_bytes.back() |= static_cast<uint8_t>(a_bit << m_bitPos);
    m_bitPos = (m_bitPos + 1) & 7;
}

void GrayScale2BitCodec::BitWriter::writeBits(uint32_t a_value, int a_nbits)
{
    for (int i = 0; i < a_nbits; ++i) writeBit((a_value >> i) & 1u);
}

void GrayScale2BitCodec::BitWriter::writeByte(uint8_t a_value)
{
    writeBits(a_value, 8);
}

uint32_t GrayScale2BitCodec::BitReader::readBits(int a_nbits)
{
    uint32_t v = 0;
    for (int i = 0; i < a_nbits; ++i) v |= (readBit() << i);
    return v;
}

uint32_t GrayScale2BitCodec::BitReader::readBit()
{
    if (m_byte_idx >= m_size) throw std::runtime_error("bitstream underrun");
    uint32_t b = (m_data[m_byte_idx] >> m_bit_pos) & 1u;
    if (++m_bit_pos == 8) { m_bit_pos = 0; ++m_byte_idx; }
    return b;
}
