#ifndef ITO_COMMON_DEFER_HPP
#define ITO_COMMON_DEFER_HPP

namespace ito::detail
{

template <typename F>
struct Defer {
    F fn;

    ~Defer()
    {
        fn();
    }
};

struct DeferHelper {
    template <typename F>
    Defer<F> operator+(F fn) const
    {
        return Defer<F>{fn};
    }
};

} // namespace ito::detail

#define ITO_DEFER_CONCAT_INNER(a, b) a##b
#define ITO_DEFER_CONCAT(a, b) ITO_DEFER_CONCAT_INNER(a, b)
#define defer                                                                                      \
    const auto ITO_DEFER_CONCAT(_ito_defer_, __LINE__) = ::ito::detail::DeferHelper{} + [&]()

#endif
