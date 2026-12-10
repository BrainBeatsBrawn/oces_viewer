// a.cc
module foo:a;

template <class Param>
auto invoke(int(*func)(Param), auto arg) {
  return func(arg);
}

struct base { operator int() { return 0; } int _; };

template <int N>
struct spec { using type = class derived; };

template <>
struct spec<0> { using type = base; };

template <int N>
class value : public spec<N>::type {};
