#include <props/props.h>

struct Thing {
    int n = 1;
};

int main() {
    props::registry::class_<Thing>().prop("n", &Thing::n);
    Thing t;
    return props::registry::get<Thing>("n").set(&t, 2) && t.n == 2 ? 0 : 1;
}
