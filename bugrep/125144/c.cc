// c.cc
module foo:c;
import :b;

int fn(int) { return 0; }
auto use(value<1> val, auto) { return invoke(fn, val); }
