#ifndef ICODEC_H
#define ICODEC_H

template<class In, class Out>
class ICodec
{
public:
    virtual ~ICodec() = default;

    [[nodiscard]] virtual Out encode(const In& input) const = 0;
    [[nodiscard]] virtual In  decode(const Out& blob)  const = 0;

protected:
    ICodec() = default;
    ICodec(const ICodec&) = default;
    ICodec& operator=(const ICodec&) = default;
    ICodec(ICodec&&) = default;
    ICodec& operator=(ICodec&&) = default;
};

#endif // ICODEC_H
