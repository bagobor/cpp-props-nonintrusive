// Properties across a class hierarchy: a derived class names its bases with
// .base<B>() and then finds their properties, including those of a base that
// is not the first one.
#include <props/props.h>

#include <iostream>
#include <string>

struct Shape {
    std::string label = "shape";
    bool visible = true;
    virtual ~Shape() = default;
};

// A second, unrelated base. In a Circle it does not sit at the start of the
// object, so reaching it needs a pointer adjustment. The library does that.
struct Tagged {
    int tag = 0;
};

struct Circle : Shape, Tagged {
    double radius = 1.0;
    std::string label = "circle"; // hides Shape::label
};

struct Wheel : Circle {
    int spokes = 12;
};

void register_all() {
    props::registry::class_<Shape>()
        .prop("label", &Shape::label)
        .prop("visible", &Shape::visible);
    props::registry::class_<Tagged>()
        .prop("tag", &Tagged::tag);
    props::registry::class_<Circle>()
        .base<Shape>()
        .base<Tagged>()
        .prop("radius", &Circle::radius)
        .prop("label", &Circle::label); // same name as in Shape: this one wins
    props::registry::class_<Wheel>()
        .base<Circle>()
        .prop("spokes", &Wheel::spokes);
}

template <class T>
void list(const char* title, const T& object) {
    std::cout << title << ":\n";
    props::registry::for_each<T>([&](const props::property& p) {
        std::cout << "  " << p.name << " = " << p.template get<T, std::string>(&object) << '\n';
    });
}

int main() {
    register_all();
    bool ok = true;

    Wheel wheel;
    list("Wheel", wheel);

    // A property of a base two levels up, set through the most derived class.
    ok &= props::registry::get<Wheel>("visible").set(&wheel, false);
    ok &= wheel.visible == false;

    // A property of the non-first base.
    ok &= props::registry::get<Wheel>("tag").set(&wheel, 7);
    ok &= wheel.tag == 7;

    // "label" is registered by Shape and by Circle. Through Circle or Wheel
    // the Circle one is found; Shape's own is still there through Shape.
    ok &= props::registry::get<Wheel>("label").set(&wheel, "front wheel");
    ok &= wheel.Circle::label == "front wheel";
    ok &= wheel.Shape::label == "shape";

    // The static type of the pointer decides what is found. Through Shape*
    // only Shape's properties exist, even though the object is a Wheel.
    Shape* as_shape = &wheel;
    ok &= !props::registry::get<Shape>("radius");
    ok &= props::registry::get<Shape>("label").set(as_shape, "base label");
    ok &= wheel.Shape::label == "base label";

    // A property found through Wheel does not accept an unrelated object.
    Tagged other;
    ok &= !props::registry::get<Wheel>("spokes").set(&other, 3);

    list("Wheel after the changes", wheel);
    list("the same object as a Shape", *as_shape);

    std::cout << (ok ? "ok" : "FAILED") << '\n';
    return ok ? 0 : 1;
}
