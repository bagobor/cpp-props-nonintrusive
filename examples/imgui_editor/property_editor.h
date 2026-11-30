// A Dear ImGui editor for any class that registered its properties.
// edit_properties(object) draws one widget per property, chosen by the
// property's value type, and writes changes back through the property.
#pragma once

#include <props/props.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <map>
#include <string>
#include <typeinfo>

namespace property_editor {

// Splits "a=1;b=2" into a map.
inline std::map<std::string, std::string> parse_attributes(const std::string& text) {
    std::map<std::string, std::string> out;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find(';', start);
        if (end == std::string::npos) end = text.size();
        const std::string item = text.substr(start, end - start);
        const std::size_t eq = item.find('=');
        if (eq != std::string::npos) out[item.substr(0, eq)] = item.substr(eq + 1);
        start = end + 1;
    }
    return out;
}

template <class N>
bool attribute(const std::map<std::string, std::string>& attributes, const char* key, N& out) {
    const auto it = attributes.find(key);
    return it != attributes.end() && props::aux::from_text(it->second, out);
}

inline bool is_integer(const std::type_info& t) {
    return t == typeid(short) || t == typeid(unsigned short) || t == typeid(int) || t == typeid(unsigned) ||
        t == typeid(long) || t == typeid(long long);
}

inline bool is_real(const std::type_info& t) {
    return t == typeid(float) || t == typeid(double);
}

// Draws the widget for one property. Returns true when the user changed the
// value and the property accepted it.
//
// Attributes understood, from the string given at registration:
//   min, max   limits; with both, the widget is a slider
//   step       drag speed
//   help       tooltip text
template <class T>
bool edit_property(T& object, const props::property& p) {
    const std::map<std::string, std::string> attributes = parse_attributes(p.atributes);
    const char* label = p.name.c_str();
    bool changed = false;

    ImGui::PushID(label);
    ImGui::BeginDisabled(p.is_read_only());

    if (p.value_type == typeid(bool)) {
        bool v = p.template get<T, bool>(&object);
        if (ImGui::Checkbox(label, &v)) changed = p.set(&object, v);
    } else if (is_integer(p.value_type)) {
        long long v = p.template get<T, long long>(&object);
        long long lo = 0, hi = 0;
        const bool has_lo = attribute(attributes, "min", lo);
        const bool has_hi = attribute(attributes, "max", hi);
        float step = 1.0f;
        attribute(attributes, "step", step);
        const bool edited = has_lo && has_hi
            ? ImGui::SliderScalar(label, ImGuiDataType_S64, &v, &lo, &hi)
            : ImGui::DragScalar(label, ImGuiDataType_S64, &v, step, has_lo ? &lo : nullptr, has_hi ? &hi : nullptr);
        if (edited) changed = p.set(&object, v);
    } else if (is_real(p.value_type)) {
        double v = p.template get<T, double>(&object);
        double lo = 0, hi = 0;
        const bool has_lo = attribute(attributes, "min", lo);
        const bool has_hi = attribute(attributes, "max", hi);
        float step = 0.01f;
        attribute(attributes, "step", step);
        const bool edited = has_lo && has_hi
            ? ImGui::SliderScalar(label, ImGuiDataType_Double, &v, &lo, &hi, "%.3f")
            : ImGui::DragScalar(label, ImGuiDataType_Double, &v, step, has_lo ? &lo : nullptr, has_hi ? &hi : nullptr, "%.3f");
        if (edited) changed = p.set(&object, v);
    } else if (p.value_type == typeid(std::string)) {
        std::string v = p.template get<T, std::string>(&object);
        if (ImGui::InputText(label, &v)) changed = p.set(&object, v);
    } else {
        // A type with no widget: show its text form.
        ImGui::LabelText(label, "%s", p.template get<T, std::string>(&object).c_str());
    }

    ImGui::EndDisabled();

    const auto help = attributes.find("help");
    if (help != attributes.end() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::SetTooltip("%s", help->second.c_str());
    }
    ImGui::PopID();
    return changed;
}

// Draws a widget for every property of `object`. Returns how many properties
// were drawn.
template <class T>
int edit_properties(T& object) {
    int count = 0;
    ImGui::PushID(&object);
    props::registry::for_each<T>([&](const props::property& p) {
        edit_property(object, p);
        ++count;
    });
    ImGui::PopID();
    return count;
}

} // namespace property_editor
