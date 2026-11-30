// props with an entity-component system. EnTT stores the components; props
// gives each component type properties that can be listed and set by name.
// Together they give what a game console or an editor needs: print any
// entity, and apply "Component.property=value" to it, without code written
// for the particular component.
#include <props/props.h>

#include <entt/entt.hpp>

#include <functional>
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

// What the program can do with one component type without knowing the type.
struct ComponentInfo {
    std::string name;
    std::function<void(const entt::registry&, entt::entity, std::ostream&)> print;
    std::function<bool(entt::registry&, entt::entity, const std::string& property, const std::string& value)> set;
};

template <class C>
ComponentInfo describe(const char* name) {
    ComponentInfo info;
    info.name = name;
    info.print = [name](const entt::registry& world, entt::entity e, std::ostream& out) {
        const C* component = world.try_get<C>(e);
        if (!component) return;
        props::registry::for_each<C>([&](const props::property& p) {
            out << "  " << name << '.' << p.name << " = " << p.template get<C, std::string>(component) << '\n';
        });
    };
    info.set = [](entt::registry& world, entt::entity e, const std::string& property, const std::string& value) {
        C* component = world.try_get<C>(e);
        if (!component) return false;
        return props::registry::get<C>(property.c_str()).set(component, value);
    };
    return info;
}

std::vector<ComponentInfo> register_components() {
    props::registry::class_<Position>().prop("x", &Position::x).prop("y", &Position::y);
    props::registry::class_<Health>().prop("current", &Health::current).prop("max", &Health::max);
    props::registry::class_<Name>().prop("value", &Name::value);
    return { describe<Name>("Name"), describe<Position>("Position"), describe<Health>("Health") };
}

void print_entity(const std::vector<ComponentInfo>& components, const entt::registry& world, entt::entity e) {
    std::cout << "entity " << entt::to_integral(e) << ":\n";
    for (const ComponentInfo& c : components) c.print(world, e, std::cout);
}

// Applies "Component.property=value" to the entity. Returns false when the
// command is malformed, the entity has no such component, the component has
// no such property, or the value does not convert.
bool apply(const std::vector<ComponentInfo>& components, entt::registry& world, entt::entity e, const std::string& command) {
    const std::size_t dot = command.find('.');
    const std::size_t eq = command.find('=');
    if (dot == std::string::npos || eq == std::string::npos || dot > eq) return false;
    const std::string component = command.substr(0, dot);
    const std::string property = command.substr(dot + 1, eq - dot - 1);
    const std::string value = command.substr(eq + 1);
    for (const ComponentInfo& c : components) {
        if (c.name == component) return c.set(world, e, property, value);
    }
    return false;
}

int main() {
    const std::vector<ComponentInfo> components = register_components();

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
