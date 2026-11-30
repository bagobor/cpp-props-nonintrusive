// Second translation unit that includes props.h, so the build fails at link
// time if the header ever defines something non-inline again.
#include <props/props.h>

namespace {
struct Other {
    int v = 7;
};
}

int other_tu_lookup() {
    props::registry::class_<Other>().prop("v", &Other::v);
    Other o;
    return props::registry::get<Other>("v").get<Other, int>(&o);
}
