// props with an entity-component system. EnTT stores the components; props
// gives each component type properties that can be listed and set by name.
// Together they give what a game console or an editor needs: print any
// entity, and apply "Component.property=value" to it, without code written
// for the particular component.
#include <props/props.h>

#include <entt/entt.hpp>

#include <iostream>
#include <string>
#include <vector>

struct Position {
    float x = 0, y = 0;
};

struct Health {
    int current = 100;
    int max = 100;
};

struct Name {
    std::string value;
};

// Ties EnTT's storage for a component type to what props knows about it.
// Nothing here is written per component: the registered class does the work.
struct Component {
    entt::id_type storage;
    props::class_info type;
};

template <class C>
Component component() {
    return { entt::type_hash<C>::value(), props::registry::type_of<C>() };
}

std::vector<Component> register_components() {
    props::registry::class_<Position>("Position").prop("x", &Position::x).prop("y", &Position::y);
    props::registry::class_<Health>("Health").prop("current", &Health::current).prop("max", &Health::max);
    props::registry::class_<Name>("Name").prop("value", &Name::value);
    return { component<Name>(), component<Position>(), component<Health>() };
}

void print_entity(const std::vector<Component>& components, const entt::registry& world, entt::entity e) {
    std::cout << "entity " << entt::to_integral(e) << ":\n";
    for (const Component& c : components) {
        const auto* storage = world.storage(c.storage);
        if (!storage || !storage->contains(e)) continue;
        // EnTT hands back an untyped pointer; the class found at run time gives it its properties.
        const props::object_ref object = c.type.bind(storage->value(e));
        c.type.for_each([&](const props::property& p) {
            std::cout << "  " << c.type.name() << '.' << p.name << " = " << p.get<std::string>(object) << '\n';
        });
    }
}

// Applies "Component.property=value" to the entity. Returns false when the
// command is malformed, the entity has no such component, the component has
// no such property, or the value does not convert.
bool apply(const std::vector<Component>& components, entt::registry& world, entt::entity e, const std::string& command) {
    const std::size_t dot = command.find('.');
    const std::size_t eq = command.find('=');
    if (dot == std::string::npos || eq == std::string::npos || dot > eq) return false;
    const std::string property = command.substr(dot + 1, eq - dot - 1);
    const std::string value = command.substr(eq + 1);

    const props::class_info type = props::registry::find(command.substr(0, dot));
    for (const Component& c : components) {
        if (c.type != type) continue;
        auto* storage = world.storage(c.storage);
        if (!storage || !storage->contains(e)) return false;
        return type.bind(storage->value(e)).set(property, value);
    }
    return false;
}

int main() {
    const std::vector<Component> components = register_components();

    entt::registry world;
    const entt::entity hero = world.create();
    world.emplace<Name>(hero, Name{ "hero" });
    world.emplace<Position>(hero);
    world.emplace<Health>(hero);

    const entt::entity rock = world.create();
    world.emplace<Name>(rock, Name{ "rock" });
    world.emplace<Position>(rock, Position{ 4, 2 });

    print_entity(components, world, hero);
    print_entity(components, world, rock);

    struct Step {
        entt::entity entity;
        const char* command;
        bool expected;
    };
    const Step steps[] = {
        { hero, "Position.x=12.5", true },
        { hero, "Health.current=40", true },
        { hero, "Name.value=Hero of Time", true },
        { hero, "Health.current=lots", false }, // not a number
        { hero, "Health.mana=5", false },       // no such property
        { rock, "Health.current=1", false },    // the rock has no Health
        { rock, "Velocity.x=1", false },        // no such component
        { rock, "Position.y=-3", true },
    };

    bool ok = true;
    std::cout << "commands:\n";
    for (const Step& step : steps) {
        const bool applied = apply(components, world, step.entity, step.command);
        ok &= applied == step.expected;
        std::cout << "  entity " << entt::to_integral(step.entity) << ' ' << step.command
                  << (applied ? "  ok" : "  rejected") << '\n';
    }

    print_entity(components, world, hero);
    print_entity(components, world, rock);

    ok &= world.get<Position>(hero).x == 12.5f;
    ok &= world.get<Health>(hero).current == 40;
    ok &= world.get<Name>(hero).value == "Hero of Time";
    ok &= world.get<Position>(rock).y == -3.0f;

    std::cout << (ok ? "ok" : "FAILED") << '\n';
    return ok ? 0 : 1;
}
