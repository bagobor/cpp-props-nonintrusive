#pragma once

// Requires C++17.

#include <any>
#include <cerrno>
#include <clocale>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <istream>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace props {

namespace aux {
	template <class T>
	struct is_char_like : std::integral_constant<bool,
		std::is_same<T, char>::value || std::is_same<T, signed char>::value || std::is_same<T, unsigned char>::value> {};

	template <class T, class = void>
	struct is_ostreamable : std::false_type {};
	template <class T>
	struct is_ostreamable<T, std::void_t<decltype(std::declval<std::ostream&>() << std::declval<const T&>())>> : std::true_type {};

	template <class T, class = void>
	struct is_istreamable : std::false_type {};
	template <class T>
	struct is_istreamable<T, std::void_t<decltype(std::declval<std::istream&>() >> std::declval<T&>())>> : std::true_type {};

	// Text form of a value. Numbers round-trip exactly through from_text,
	// "inf" and "-inf" included; every NaN is written "nan" and reads back as
	// a NaN, without its sign or payload. char types are a single character;
	// bool is "1"/"0". A type with no text form gives an empty string.
	template <class T>
	std::string to_text(const T& v)
	{
		if constexpr (std::is_same_v<T, bool>) {
			return v ? "1" : "0";
		} else if constexpr (is_char_like<T>::value) {
			return std::string(1, static_cast<char>(v));
		} else if constexpr (std::is_integral_v<T>) {
			return std::to_string(+v);
		} else if constexpr (std::is_floating_point_v<T>) {
			// One spelling on every platform for what is not a finite number.
			if (std::isnan(v)) return "nan";
			if (std::isinf(v)) return v < 0 ? "-inf" : "inf";
			std::ostringstream os;
			os.imbue(std::locale::classic());
			os.precision(std::numeric_limits<T>::max_digits10);
			os << v;
			return os.str();
		} else if constexpr (std::is_convertible_v<const T&, std::string>) {
			return v;
		} else if constexpr (is_ostreamable<T>::value) {
			std::ostringstream os;
			os.imbue(std::locale::classic());
			os << v;
			return os.str();
		} else {
			(void)v;
			return std::string();
		}
	}

	inline std::string to_text(const char* v) { return v ? std::string(v) : std::string(); }

	// True when the whole of `s` is a decimal number: an optional sign, digits
	// with at most one '.' among them, and an optional exponent. This is less
	// than strtod takes: no whitespace, no hexadecimal, no words.
	inline bool is_decimal_number(const std::string& s) {
		const std::size_t n = s.size();
		std::size_t i = 0;
		std::size_t digits = 0;
		const auto digit = [&] { return i < n && s[i] >= '0' && s[i] <= '9'; };
		if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
		for (; digit(); ++i) ++digits;
		if (i < n && s[i] == '.') {
			for (++i; digit(); ++i) ++digits;
		}
		if (!digits) return false;
		if (i < n && (s[i] == 'e' || s[i] == 'E')) {
			++i;
			if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
			if (!digit()) return false;
			while (digit()) ++i;
		}
		return i == n;
	}

	// Parses the whole of `s` into `out`. Returns false, leaving `out`
	// untouched, when `s` is not exactly one value of type T: empty or
	// malformed text, whitespace before or after the value, or a number T
	// cannot hold. A floating-point value is a decimal number, or one of
	// "inf", "+inf", "-inf" and "nan"; a number too large for T, or so small
	// that it reads as zero, is refused. A std::string takes any text as it
	// is, and a char type takes any one character.
	template <class T>
	bool from_text(const std::string& s, T& out)
	{
		if constexpr (std::is_same_v<T, std::string>) {
			out = s;
			return true;
		} else if constexpr (std::is_same_v<T, bool>) {
			if (s == "1" || s == "true") { out = true; return true; }
			if (s == "0" || s == "false") { out = false; return true; }
			return false;
		} else if constexpr (is_char_like<T>::value) {
			if (s.size() != 1) return false;
			out = static_cast<T>(s[0]);
			return true;
		} else if constexpr (std::is_integral_v<T>) {
			const bool negative = !s.empty() && s[0] == '-';
			const std::size_t first = (!s.empty() && (s[0] == '-' || s[0] == '+')) ? 1 : 0;
			if (s.size() == first || s[first] < '0' || s[first] > '9') return false;
			char* end = nullptr;
			errno = 0;
			if constexpr (std::is_signed_v<T>) {
				const long long v = std::strtoll(s.c_str(), &end, 10);
				if (errno == ERANGE || end != s.c_str() + s.size()) return false;
				if (v < static_cast<long long>(std::numeric_limits<T>::min()) ||
					v > static_cast<long long>(std::numeric_limits<T>::max())) return false;
				out = static_cast<T>(v);
			} else {
				if (negative) return false;
				const unsigned long long v = std::strtoull(s.c_str(), &end, 10);
				if (errno == ERANGE || end != s.c_str() + s.size()) return false;
				if (v > static_cast<unsigned long long>(std::numeric_limits<T>::max())) return false;
				out = static_cast<T>(v);
			}
			return true;
		} else if constexpr (std::is_floating_point_v<T>) {
			if (s == "nan") { out = std::numeric_limits<T>::quiet_NaN(); return true; }
			if (s == "inf" || s == "+inf") { out = std::numeric_limits<T>::infinity(); return true; }
			if (s == "-inf") { out = -std::numeric_limits<T>::infinity(); return true; }
			if (!is_decimal_number(s)) return false;
			// strtod expects the decimal point of the C locale, which a
			// program may have changed; the text has a '.'.
			const char* text = s.c_str();
			std::string local;
			const std::size_t dot = s.find('.');
			if (dot != std::string::npos) {
				const char* const point = std::localeconv()->decimal_point;
				if (point && std::string_view(point) != ".") {
					local = s;
					local.replace(dot, 1, point);
					text = local.c_str();
				}
			}
			char* end = nullptr;
			errno = 0;
			T v;
			if constexpr (std::is_same_v<T, float>) v = std::strtof(text, &end);
			else if constexpr (std::is_same_v<T, double>) v = std::strtod(text, &end);
			else v = std::strtold(text, &end);
			if (*end != '\0') return false;
			// Out of range at either end. A value below the smallest
			// normal one that is still not zero is taken.
			if (std::isinf(v) || (v == 0 && errno == ERANGE)) return false;
			out = v;
			return true;
		} else if constexpr (std::is_default_constructible_v<T> && is_istreamable<T>::value) {
			// operator>> would skip whitespace in front of the value.
			if (!s.empty() && std::isspace(s[0], std::locale::classic())) return false;
			std::istringstream is(s);
			is.imbue(std::locale::classic());
			T v{};
			if (!(is >> v)) return false;
			if (is.peek() != std::istringstream::traits_type::eof()) return false;
			out = std::move(v);
			return true;
		} else {
			(void)s;
			(void)out;
			return false;
		}
	}
}

namespace aux {
	template<class... Ts>
	bool any_to_text_as(const std::any& v, std::string& out) {
		return ((v.type() == typeid(Ts) ? (out = to_text(*std::any_cast<Ts>(&v)), true) : false) || ...);
	}

	// Text form of the value `v` holds, for the types a property can convert
	// from: the arithmetic types and the string types. Returns false for an
	// empty `v`, a null `const char*` and any other type.
	inline bool any_to_text(const std::any& v, std::string& out) {
		if (v.type() == typeid(const char*)) {
			const char* text = *std::any_cast<const char*>(&v);
			if (!text) return false;
			out = text;
			return true;
		}
		return any_to_text_as<bool, char, signed char, unsigned char, short, unsigned short, int, unsigned int,
			long, unsigned long, long long, unsigned long long, float, double, long double,
			std::string, std::string_view>(v, out);
	}
}

	struct prop_holder {
		enum data_type_t {
			wchar_value,
			char16_value,
			char32_value,
			char_value,
			uchar_value,
			short_value,
			ushort_value,
			integer_value,
			uinteger_value,
			float_value,
			double_value,
			bool_value,
			longlong_value,
			unknowns_type_value,
			data_type_mask = 0xff
		};

		template<typename V> static data_type_t get_type_enum() { return unknowns_type_value; }

		//TODO:
		enum container_type_t {
			stdstring_type = 1 << 16,
			stdvector_type = 2 << 16,
			stdlist_type = 4 << 16,
			stdcontainer_type_mask = 0xff0000
		};

		virtual data_type_t get_valuetype_enum() const { return unknowns_type_value; }

		prop_holder() : read_only(false) {}
		virtual ~prop_holder() {}
		// Returns false when the property is read-only, the owner is null or the text does not parse.
		virtual bool from_string(void* owner, const std::string&) const = 0;
		virtual std::string to_string(const void* owner) const = 0;
		// The value as a std::any holding the property's value type; empty when the owner is null.
		virtual std::any to_any(const void* owner) const = 0;
		// Writes the value when `v` holds exactly the property's value type.
		virtual bool from_any(void* owner, const std::any& v) const = 0;
		// The value `text` reads as, in a std::any holding the property's value
		// type; empty when the text is not one value of that type.
		virtual std::any parse(const std::string& text) const { (void)text; return std::any(); }
		bool read_only;
	};

	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<int>() { return integer_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<unsigned int>() { return uinteger_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<wchar_t>() { return wchar_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<char16_t>() { return char16_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<char32_t>() { return char32_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<char>() { return char_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<unsigned char>() { return uchar_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<short>() { return short_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<unsigned short>() { return ushort_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<float>() { return float_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<double>() { return double_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<bool>() { return bool_value; }
	template<> inline prop_holder::data_type_t prop_holder::get_type_enum<long long>() { return longlong_value; }

	// Access by value type alone. `owner` must point to an object of the class
	// the property was registered for. ValueType is always a plain value type:
	// no const, no reference.
	template<class ValueType>
	struct prop_holder_v : prop_holder {

		data_type_t get_valuetype_enum() const override { return prop_holder::get_type_enum<ValueType>(); }

		virtual ValueType get_value(const void* owner) const = 0;
		virtual bool set_value(void* owner, const ValueType&) const = 0;

		std::any to_any(const void* owner) const override {
			return owner ? std::any(get_value(owner)) : std::any();
		}

		bool from_any(void* owner, const std::any& v) const override {
			const ValueType* exact = std::any_cast<ValueType>(&v);
			return exact && owner ? set_value(owner, *exact) : false;
		}

		std::any parse(const std::string& text) const override {
			if constexpr (std::is_default_constructible_v<ValueType>) {
				ValueType v{};
				return aux::from_text(text, v) ? std::any(std::move(v)) : std::any();
			} else {
				(void)text;
				return std::any();
			}
		}
	};

	template<class OwnerType, class ValueType>
	struct prop_holder_t : prop_holder_v<ValueType> {

		virtual ValueType get(const OwnerType*) const = 0;
		virtual bool set(OwnerType*, const ValueType&) const = 0;

		ValueType get_value(const void* owner) const override { return get(static_cast<const OwnerType*>(owner)); }
		bool set_value(void* owner, const ValueType& v) const override { return set(static_cast<OwnerType*>(owner), v); }
	};

	template<class T, class V>
	struct prop_holder_m_const : prop_holder_t<T, V> {
		typedef V const T::* const mptr_t;
		mptr_t ptr;

		prop_holder_m_const(mptr_t p) : ptr(p) { this->read_only = true; }

		bool set(T*, const V&) const override { return false; }
		bool from_string(void*, const std::string&) const override { return false; }

		V get(const T* po) const override { return po ? po->*ptr : V(); }
		std::string to_string(const void* owner) const override {
			if (!owner) return std::string();
			const T* ot = static_cast<const T*>(owner);
			return aux::to_text(ot->*ptr);
		}
	};

	template<class T, class V>
	struct prop_holder_m : prop_holder_t<T, V> {
		typedef V T::* mptr_t;
		mptr_t ptr;

		prop_holder_m(mptr_t p) : ptr(p) { this->read_only = false; }

		V get(const T* po) const override { return po ? po->*ptr : V(); }

		bool set(T* po, const V& v) const override {
			if (this->read_only || !po) return false;
			po->*ptr = v;
			return true;
		}

		bool from_string(void* owner, const std::string& str) const override {
			if (this->read_only || !owner) return false;
			T* ot = static_cast<T*>(owner);
			return aux::from_text(str, ot->*ptr);
		}

		std::string to_string(const void* owner) const override {
			if (!owner) return std::string();
			const T* ot = static_cast<const T*>(owner);
			return aux::to_text(ot->*ptr);
		}
	};

	template<class OwnerType, typename ValueType>
	struct prop_holder_f : prop_holder_t<OwnerType, ValueType> {
		typedef std::function<void(OwnerType*, const ValueType&)> setter_t;
		typedef std::function<ValueType(const OwnerType*)> getter_t;

		getter_t getter;
		setter_t setter;

		prop_holder_f(getter_t g, setter_t s) : getter(std::move(g)), setter(std::move(s))
			{ this->read_only = setter ? false : true; }

		ValueType get(const OwnerType* po) const override {
			return (po && getter) ? getter(po) : ValueType();
		}

		bool set(OwnerType* po, const ValueType& v) const override {
			if (this->read_only || !po) return false;
			setter(po, v);
			return true;
		}

		bool from_string(void* owner, const std::string& str) const override {
			if (this->read_only || !owner) return false;
			OwnerType* ot = static_cast<OwnerType*>(owner);
			ValueType v{};
			if (!aux::from_text(str, v)) return false;
			setter(ot, v);
			return true;
		}

		std::string to_string(const void* owner) const override {
			if (!owner || !getter) return std::string();
			const OwnerType* ot = static_cast<const OwnerType*>(owner);
			return aux::to_text(getter(ot));
		}
	};


class property;

struct void_type {};

// Properties by name: an open-addressing hash table that is at most half
// full, so a lookup usually ends at the first slot it tries. It does not own
// the names; they must outlive it.
class name_index {
public:
	// Reads the name eight bytes at a time, so a name of up to eight
	// characters costs one multiplication. Usable in a constant expression.
	static constexpr std::uint32_t hash(std::string_view name) {
		const std::uint64_t k = 0x9E3779B97F4A7C15ull;
		const char* p = name.data();
		std::size_t n = name.size();
		std::uint64_t h = n * k;
		while (n > 8) {
			h = (h ^ load64(p)) * k;
			h ^= h >> 32;
			p += 8;
			n -= 8;
		}
		// The last one to eight characters. The two reads overlap when there
		// are fewer than eight; the length mixed in above tells such names apart.
		std::uint64_t tail = 0;
		if (n >= 4) {
			tail = (load32(p) << 32) | load32(p + n - 4);
		} else if (n > 0) {
			tail = (byte(p[0]) << 16) | (byte(p[n >> 1]) << 8) | byte(p[n - 1]);
		}
		h = (h ^ tail) * k;
		return static_cast<std::uint32_t>(h >> 32);
	}

	// `h` must be hash(name).
	const property* find(std::string_view name, std::uint32_t h) const {
		if (slots.empty()) return nullptr;
		const std::size_t mask = slots.size() - 1;
		for (std::size_t i = h & mask;; i = (i + 1) & mask) {
			const slot_t& slot = slots[i];
			if (!slot.prop) return nullptr;
			if (slot.hash == h && slot.name == name) return slot.prop;
		}
	}

	// Adds the name, or replaces the property it leads to. `prop` must not be null.
	void set(std::string_view name, const property* prop) {
		if ((count + 1) * 2 > slots.size()) grow();
		if (place(name, hash(name), prop)) ++count;
	}

	void clear() {
		slots.clear();
		count = 0;
	}

	std::size_t size() const { return count; }

private:
	// Byte by byte, so that they work in a constant expression; compilers turn each into one load.
	static constexpr std::uint64_t byte(char c) { return static_cast<unsigned char>(c); }
	static constexpr std::uint64_t load32(const char* p) {
		return byte(p[0]) | (byte(p[1]) << 8) | (byte(p[2]) << 16) | (byte(p[3]) << 24);
	}
	static constexpr std::uint64_t load64(const char* p) { return load32(p) | (load32(p + 4) << 32); }

	struct slot_t {
		std::string_view name;
		const property* prop = nullptr; // null marks a free slot
		std::uint32_t hash = 0;
	};

	// Returns true when the name was new.
	bool place(std::string_view name, std::uint32_t h, const property* prop) {
		const std::size_t mask = slots.size() - 1;
		for (std::size_t i = h & mask;; i = (i + 1) & mask) {
			slot_t& slot = slots[i];
			if (!slot.prop) {
				slot.name = name;
				slot.prop = prop;
				slot.hash = h;
				return true;
			}
			if (slot.hash == h && slot.name == name) {
				slot.prop = prop;
				return false;
			}
		}
	}

	void grow() {
		std::vector<slot_t> old(slots.empty() ? 8 : slots.size() * 2);
		old.swap(slots);
		for (const slot_t& slot : old) {
			if (slot.prop) place(slot.name, slot.hash, slot.prop);
		}
	}

	std::vector<slot_t> slots; // size is zero or a power of two
	std::size_t count = 0;
};

// A property name with its hash. Made from a literal with the _name suffix,
// the hash is computed by the compiler:
//
//     using namespace props::literals;
//     const props::property& p = props::registry::get<A>("value"_name);
//
// It does not own the text.
struct hashed_name {
	constexpr explicit hashed_name(std::string_view text) : text(text), hash(name_index::hash(text)) {}
	std::string_view text;
	std::uint32_t hash;
};

namespace literals {
	constexpr hashed_name operator""_name(const char* text, std::size_t size) {
		return hashed_name(std::string_view(text, size));
	}
}

// What the registry knows about one class.
struct class_record_t {

	// A registered base class, and the conversion from an object of this class to that base.
	struct base_t {
		class_record_t* record;
		const void* (*upcast)(const void*);
	};
	std::vector<base_t> base_classes;

	static const property& empty_property();

	class_record_t(const std::type_info& ti) : ti(ti) {}
	std::map<std::string, std::shared_ptr<property> > properties;

	// The same properties by hashed name, for lookup. The names point into
	// those held by `properties`. registry::class_builder keeps the two in
	// step; code that changes `properties` itself must do the same.
	name_index index;

	// The same properties again in one block of memory, in the order of
	// `properties`, so that visiting them all does not walk the map. Each
	// name points into `properties` and comes with its hash.
	struct item_t {
		std::string_view name;
		std::uint32_t hash;
		const property* prop;
	};
	std::vector<item_t> ordered;

	const property* find(std::string_view name) const { return index.find(name, name_index::hash(name)); }
	const std::type_info& ti;

	// The name given with registry::class_<T>("name"); empty when none was given.
	std::string name;

	// False until registry::class_<T>() is called, and again after registry::Clear().
	bool registered = false;
};

namespace aux {
	typedef std::map<std::type_index, std::shared_ptr<class_record_t>> types_t;

	// Function-local so that registration from static initialisers finds the map already built.
	inline types_t& types() {
		static types_t all;
		return all;
	}

	template<class T>
	class_record_t*& record_slot() {
		static class_record_t* rec = nullptr;
		return rec;
	}

	// The record of class T, or null when T was never registered. Set by
	// registry::class_<T>(), so finding it costs no search.
	template<class T>
	class_record_t*& record_of() {
		return record_slot<typename std::remove_cv<T>::type>();
	}

	typedef std::map<std::string, class_record_t*, std::less<>> names_t;

	// Class records by the name they were registered under.
	inline names_t& names() {
		static names_t all;
		return all;
	}

	// Gives `rec` the name `name`. A class has one name: the previous one is
	// dropped. A name belongs to one class: a class that had it loses it.
	inline void set_name(class_record_t& rec, std::string_view name) {
		if (rec.name == name) return;
		names_t& all = names();
		if (!rec.name.empty()) all.erase(rec.name);
		rec.name.assign(name.data(), name.size());
		if (rec.name.empty()) return;
		auto it = all.find(rec.name);
		if (it != all.end()) {
			it->second->name.clear();
			it->second = &rec;
		} else {
			all.emplace(rec.name, &rec);
		}
	}

	inline const class_record_t* find_record(const std::type_info& ti) {
		const types_t& all = types();
		auto it = all.find(std::type_index(ti));
		return it == all.end() ? nullptr : it->second.get();
	}

	// Converts `p`, an object of the class `from` describes, to its base class
	// `to`. Returns null when `to` is neither that class nor one of its
	// registered bases.
	inline const void* upcast(const class_record_t* from, const std::type_info& to, const void* p) {
		if (!from || !p) return nullptr;
		if (from->ti == to) return p;
		for (const class_record_t::base_t& b : from->base_classes) {
			if (const void* found = upcast(b.record, to, b.upcast(p))) return found;
		}
		return nullptr;
	}

	typedef const void* (*upcast_fn)(const void*);

	// Finds the way from the class `from` describes to its base class `to`,
	// the one upcast takes: at each class, through the first base that leads
	// to `to`. Returns false when there is none. Otherwise `length` is the
	// number of conversions on that way, zero when `from` is `to` itself, and
	// `path` holds the first `max` of them. When the way is longer than
	// `max`, `rest` gets the class those `max` conversions lead to, where the
	// rest of the way starts. A way longer than `max` is still the one
	// reported: a shorter way through a later base is not taken, since in a
	// class that holds `to` twice it ends in the other one.
	inline bool upcast_path(const class_record_t* from, const std::type_info& to, upcast_fn* path, std::size_t max, std::size_t& length,
		const class_record_t** rest = nullptr, std::size_t depth = 0) {
		if (!from) return false;
		if (from->ti == to) {
			length = depth;
			return true;
		}
		for (const class_record_t::base_t& b : from->base_classes) {
			if (upcast_path(b.record, to, path, max, length, rest, depth + 1)) {
				if (depth < max) path[depth] = b.upcast;
				else if (depth == max && rest) *rest = from;
				return true;
			}
		}
		return false;
	}

	// True for a type a property can have as its value type: no const, no
	// volatile, no reference. typeid ignores all three, so a check of typeid
	// alone would let them through.
	template<class V>
	struct is_plain_value : std::is_same<V, typename std::remove_cv<typename std::remove_reference<V>::type>::type> {};

	// The records registry::for_each has visited so far. Holds the first 16
	// without allocating; a larger hierarchy spills into the vector.
	struct visited_t {
		enum { inline_size = 16 };
		const class_record_t* first[inline_size];
		std::vector<const class_record_t*> rest;
		std::size_t count = 0;

		const class_record_t* at(std::size_t i) const { return i < inline_size ? first[i] : rest[i - inline_size]; }

		void add(const class_record_t* rec) {
			if (count < inline_size) first[count] = rec; else rest.push_back(rec);
			++count;
		}

		bool has(const class_record_t* rec) const {
			for (std::size_t i = 0; i < count; ++i) if (at(i) == rec) return true;
			return false;
		}

		bool has_name(std::string_view name, std::uint32_t hash) const {
			for (std::size_t i = 0; i < count; ++i) {
				if (at(i)->index.find(name, hash)) return true;
			}
			return false;
		}
	};

	// Calls fn(const property&) for each property of `rec`, then for those of
	// its base classes. A name is reported once, from the first class visited
	// that registered it, and a base reached by two paths is visited once.
	template<class F>
	void visit_properties(const class_record_t& rec, visited_t& visited, F& fn) {
		if (visited.has(&rec)) return;
		if (visited.count == 0) {
			// The first class: nothing can hide its properties.
			for (const class_record_t::item_t& item : rec.ordered) fn(*item.prop);
		} else {
			for (const class_record_t::item_t& item : rec.ordered) {
				if (!visited.has_name(item.name, item.hash)) fn(*item.prop);
			}
		}
		visited.add(&rec);
		for (const class_record_t::base_t& b : rec.base_classes) {
			visit_properties(*b.record, visited, fn);
		}
	}

	// Finds a property by name in `rec`, then in its base classes in the order
	// they were registered. Returns null when there is none.
	inline const property* find_property(const class_record_t& rec, std::string_view name, std::uint32_t hash) {
		if (const property* own = rec.index.find(name, hash)) return own;
		for (const class_record_t::base_t& b : rec.base_classes) {
			if (const property* found = find_property(*b.record, name, hash)) return found;
		}
		return nullptr;
	}

	inline const property* find_property(const class_record_t& rec, std::string_view name) {
		return find_property(rec, name, name_index::hash(name));
	}
}

class object_ref;

// A registered class, known only at run time. Cheap to copy. An empty one
// tests false, has no name and no properties.
class class_info {
public:
	class_info() = default;
	explicit class_info(const class_record_t* rec) : rec(rec && rec->registered ? rec : nullptr) {}

	explicit operator bool() const { return rec != nullptr; }

	// The name given with registry::class_<T>("name"); empty when none was given.
	const std::string& name() const {
		static const std::string none;
		return rec ? rec->name : none;
	}

	// typeid of the class; typeid(props::void_type) for an empty class_info.
	const std::type_info& type() const { return rec ? rec->ti : typeid(void_type); }

	template<class T>
	bool is() const { return rec && rec->ti == typeid(T); }

	// Same as registry::get<T>(name) for the class this describes.
	const property& get(std::string_view name) const {
		const property* p = rec ? aux::find_property(*rec, name) : nullptr;
		return p ? *p : class_record_t::empty_property();
	}

	const property& get(const char* name) const {
		return name ? get(std::string_view(name)) : class_record_t::empty_property();
	}

	const property& get(hashed_name name) const {
		const property* p = rec ? aux::find_property(*rec, name.text, name.hash) : nullptr;
		return p ? *p : class_record_t::empty_property();
	}

	// Same as registry::for_each<T>(fn) for the class this describes.
	template<class F>
	void for_each(F&& fn) const {
		if (!rec) return;
		if (rec->base_classes.empty()) {
			for (const class_record_t::item_t& item : rec->ordered) fn(*item.prop);
			return;
		}
		aux::visited_t visited;
		aux::visit_properties(*rec, visited, fn);
	}

	// Calls fn(class_info) for each base class named with base<B>(), in the order they were registered.
	template<class F>
	void for_each_base(F&& fn) const {
		if (!rec) return;
		for (const class_record_t::base_t& b : rec->base_classes) fn(class_info(b.record));
	}

	// Refers to `object` as an object of this class. `object` must point to
	// one: nothing here can check it.
	object_ref bind(void* object) const;
	object_ref bind(const void* object) const;

	const class_record_t* record() const { return rec; }

	friend bool operator==(const class_info& a, const class_info& b) { return a.rec == b.rec; }
	friend bool operator!=(const class_info& a, const class_info& b) { return a.rec != b.rec; }

private:
	const class_record_t* rec = nullptr;
};

// An object together with its class, for code that does not know the class at
// compile time. It does not own the object. It converts from a pointer to a
// registered class; the class is the static type of that pointer. An
// object_ref made from a pointer to const, or bound to one, cannot be set.
class object_ref {
public:
	object_ref() = default;

	template<class T>
	object_ref(T* object)
		: ptr(object), rec(object ? aux::record_of<T>() : nullptr), read_only(std::is_const<T>::value)
	{
		static_assert(!std::is_void<T>::value, "use class_info::bind for an untyped pointer");
	}

	object_ref(const void* object, const class_record_t* rec, bool read_only)
		: ptr(object), rec(object ? rec : nullptr), read_only(read_only) {}

	// False when the pointer was null or the class is not registered.
	explicit operator bool() const { return ptr && rec && rec->registered; }

	class_info type() const { return class_info(rec); }
	const void* data() const { return ptr; }
	bool is_const() const { return read_only; }
	const class_record_t* record() const { return rec; }

	// Shorthand for type().get(name) followed by the same call on the property.
	template<class V>
	bool set(std::string_view name, V&& value) const;
	template<class V>
	bool try_get(std::string_view name, V& out) const;
	template<class V>
	V get(std::string_view name) const;
	std::any get_any(std::string_view name) const;
	bool set_any(std::string_view name, const std::any& value) const;

private:
	const void* ptr = nullptr;
	const class_record_t* rec = nullptr;
	bool read_only = true;
};

inline object_ref class_info::bind(void* object) const { return object_ref(object, rec, false); }
inline object_ref class_info::bind(const void* object) const { return object_ref(object, rec, true); }

class property {
public:
	// A null holder makes an empty property: it tests false and every get/set on it fails.
	property(const std::type_info& owner_type, const std::type_info& value_type, std::unique_ptr<prop_holder> holder, const char* name, const char* attribs = nullptr)
		: owner_type(owner_type), value_type(value_type), name(name ? name : ""), atributes(attribs ? attribs : ""),
		  data_type(holder ? holder->get_valuetype_enum() : prop_holder::unknowns_type_value), holder(std::move(holder))
	{
	}

	// The property owns its holder, so it cannot be copied. Keep the reference registry::get returns.
	property(const property&) = delete;
	property& operator=(const property&) = delete;

	//data member property; a const member is always read-only
	template<class T, class V>
	static std::shared_ptr<property> create(V T::* p, bool read_only, const char* name, const char* attribs) {
		typedef typename std::remove_const<V>::type value_t;
		std::unique_ptr<prop_holder> holder;
		if constexpr (std::is_const_v<V>) {
			(void)read_only;
			holder.reset(new prop_holder_m_const<T, value_t>(p));
		} else {
			if (read_only)
				holder.reset(new prop_holder_m_const<T, value_t>(p));
			else
				holder.reset(new prop_holder_m<T, value_t>(p));
		}
		return std::make_shared<property>(typeid(T), typeid(value_t), std::move(holder), name, attribs);
	}

	//handle case of const data member
	template<class T, class V>
	static std::shared_ptr<property> create(V const T::* const p, const char* name, const char* attribs) {
		return create<T, const V>(p, true, name, attribs);
	}

	//getter and setter; the value type is the getter's return type without const or reference
	template<class T, class R, class A>
	static std::shared_ptr<property> create(R (T::* getter)() const, void (T::* setter)(A), const char* name, const char* attribs) {
		typedef typename std::decay<R>::type value_t;
		static_assert(std::is_same<value_t, typename std::decay<A>::type>::value,
			"the setter must take the type the getter returns");
		typename prop_holder_f<T, value_t>::getter_t g;
		typename prop_holder_f<T, value_t>::setter_t s;
		if (getter) g = [getter](const T* o) -> value_t { return (o->*getter)(); };
		if (setter) s = [setter](T* o, const value_t& v) { (o->*setter)(v); };
		std::unique_ptr<prop_holder> holder(new prop_holder_f<T, value_t>(std::move(g), std::move(s)));
		return std::make_shared<property>(typeid(T), typeid(value_t), std::move(holder), name, attribs);
	}

	//getter only: read-only property
	template<class T, class R>
	static std::shared_ptr<property> create(R (T::* getter)() const, const char* name, const char* attribs) {
		return create<T, R, R>(getter, nullptr, name, attribs);
	}

	// Every set returns true only when the value was written. It fails when the
	// property is empty or read-only, `owner` is null, T is neither the class
	// the property was registered for nor registered as derived from it, or the
	// value does not convert without loss.
	template<class T>
	bool set(T* owner, const char* s) const {
		if (typeid(const char*) != value_type)
			return set(owner, aux::to_text(s));
		else
			return set<T, const char*>(owner, s);
	}

	template<class T, class V>
	bool set(T* owner, V v) const {
		static_assert(!std::is_const<T>::value, "cannot set a property of a const object");
		typedef typename std::decay<V>::type value_t;
		return set_at<value_t>(const_cast<void*>(owner_ptr(owner)), v);
	}

	// Returns the value, or a value-initialised V when try_get would fail.
	template<class T, class V>
	V get(const T* owner) const {
		V out{};
		try_get(owner, out);
		return out;
	}

	// Reads the value into `out`. Returns false, leaving `out` untouched, when
	// the property is empty, `owner` is null, T is neither the class the
	// property was registered for nor registered as derived from it, or the
	// value does not convert to V without loss.
	template<class T, class V>
	bool try_get(const T* owner, V& out) const {
		return try_get_at(owner_ptr(owner), out);
	}

	// The same calls for an object whose class is known only at run time. They
	// fail in the same cases, and set also fails for an object_ref to const.
	bool set(object_ref owner, const char* s) const {
		if (typeid(const char*) != value_type)
			return set(owner, aux::to_text(s));
		else
			return set<const char*>(owner, s);
	}

	template<class V>
	bool set(object_ref owner, V v) const {
		typedef typename std::decay<V>::type value_t;
		return set_at<value_t>(writable_ptr(owner), v);
	}

	template<class V>
	V get(object_ref owner) const {
		V out{};
		try_get(owner, out);
		return out;
	}

	template<class V>
	bool try_get(object_ref owner, V& out) const {
		return try_get_at(owner_ptr(owner), out);
	}

	// The value as a std::any holding value_type. Empty when try_get would fail.
	std::any get_any(object_ref owner) const {
		const void* source = owner_ptr(owner);
		return source ? holder->to_any(source) : std::any();
	}

	// Writes the value `v` holds. `v` may hold value_type itself, or an
	// arithmetic or string type that converts to it without loss.
	bool set_any(object_ref owner, const std::any& v) const {
		void* target = writable_ptr(owner);
		if (!target) return false;
		if (v.type() == value_type) return holder->from_any(target, v);
		std::string text;
		return aux::any_to_text(v, text) && holder->from_string(target, text);
	}

	// Reads `text` into a value of value_type, the way set does for text, and
	// returns it in a std::any; set_any takes it. No object is needed, and a
	// read-only property parses too. Empty when the property is empty, the
	// text is not exactly one value of that type, or the type has no text
	// form.
	std::any parse(const std::string& text) const {
		return holder ? holder->parse(text) : std::any();
	}

	const std::type_info& owner_type;
	const std::type_info& value_type;

	explicit operator bool() const { return holder != nullptr; }

	// True when set always fails: the property is empty, a const member, getter-only, or registered read-only.
	bool is_read_only() const { return !holder || holder->read_only; }

	std::string name;
	std::string atributes;
	prop_holder::data_type_t data_type;

	// The holder as one of value type V; null when the property is empty or V is not exactly value_type.
	template<class V>
	const prop_holder_v<V>* holder_as() const {
		static_assert(aux::is_plain_value<V>::value, "V must be a plain value type: no const, volatile or reference");
		return holder && typeid(V) == value_type ? static_cast<const prop_holder_v<V>*>(holder.get()) : nullptr;
	}

private:

	// The part of `*owner` that is the class this property was registered for.
	// Null when the property is empty, `owner` is null, or T is neither that
	// class nor registered as derived from it. T is the static type of the
	// pointer, not the dynamic type of the object.
	template<class T>
	const void* owner_ptr(const T* owner) const {
		typedef typename std::remove_cv<T>::type owner_t;
		if (!holder || !owner) return nullptr;
		if (typeid(owner_t) == owner_type) return owner;
		return aux::upcast(aux::record_of<owner_t>(), owner_type, owner);
	}

	const void* owner_ptr(const object_ref& owner) const {
		if (!holder || !owner) return nullptr;
		return aux::upcast(owner.record(), owner_type, owner.data());
	}

	void* writable_ptr(const object_ref& owner) const {
		return owner.is_const() ? nullptr : const_cast<void*>(owner_ptr(owner));
	}

	template<class V>
	bool set_at(void* target, const V& v) const {
		if (!target) return false;
		if (typeid(V) == value_type) {
			const prop_holder_v<V>* h = static_cast<const prop_holder_v<V>*>(holder.get());
			return h->set_value(target, v);
		}
		return holder->from_string(target, aux::to_text(v));
	}

	template<class V>
	bool try_get_at(const void* source, V& out) const {
		if (!source) return false;
		if (typeid(V) == value_type) {
			const prop_holder_v<V>* h = static_cast<const prop_holder_v<V>*>(holder.get());
			out = h->get_value(source);
			return true;
		}
		return aux::from_text(holder->to_string(source), out);
	}

	std::unique_ptr<prop_holder> holder;
};

// A property whose owner class T and value type V were checked once, when it
// was made. Each access is a single virtual call, after one pointer
// conversion for each level between T and the base that registered the
// property; for a base more than four levels up, the levels past the fourth
// are searched on each access. V must be exactly the property's value type:
// nothing is converted. Get one from registry::get<T, V>(name) and keep it;
// it is cheap to copy. An empty one tests false. It refers to the property,
// so it lives no longer than a reference returned by registry::get<T>(name)
// would.
template<class T, class V>
class typed_property {
	static_assert(aux::is_plain_value<V>::value, "V must be a plain value type: no const, volatile or reference");
public:
	typed_property() = default;

	// Empty when `p` is empty, V is not its value type, or T is neither the
	// class it was registered for nor registered as derived from it.
	explicit typed_property(const property& p) {
		const prop_holder_v<V>* h = p.template holder_as<V>();
		if (!h) return;
		std::size_t length = 0;
		if (typeid(T) == p.owner_type) {
			holder = h;
		} else if (aux::upcast_path(aux::record_of<T>(), p.owner_type, steps, max_steps, length, &record)) {
			holder = h;
			step_count = length < static_cast<std::size_t>(max_steps) ? length : static_cast<std::size_t>(max_steps);
			if (length > static_cast<std::size_t>(max_steps)) owner_type = &p.owner_type; // the rest is searched from `record`
		}
	}

	explicit operator bool() const { return holder != nullptr; }

	// True when set always fails.
	bool is_read_only() const { return !holder || holder->read_only; }

	// Returns a value-initialised V when this is empty or `owner` is null.
	V get(const T* owner) const {
		const void* source = adjust(owner);
		return source ? holder->get_value(source) : V();
	}

	// Returns true only when the value was written.
	bool set(T* owner, const V& value) const {
		void* target = const_cast<void*>(adjust(owner));
		return target ? holder->set_value(target, value) : false;
	}

private:
	const void* adjust(const T* owner) const {
		if (!holder || !owner) return nullptr;
		if (!step_count && !owner_type) return owner; // the property is T's own
		const void* p = owner;
		for (std::size_t i = 0; i < step_count; ++i) p = steps[i](p);
		return owner_type ? aux::upcast(record, *owner_type, p) : p;
	}

	enum { max_steps = 4 };

	const prop_holder_v<V>* holder = nullptr;
	// For a property of a base class of T: the conversions from T to that
	// base, found once. For a base more than max_steps levels away, the
	// first max_steps are kept, and the rest of the way is searched for on
	// every access, from `record` to `owner_type`.
	aux::upcast_fn steps[max_steps] = {};
	std::size_t step_count = 0;
	const class_record_t* record = nullptr;
	const std::type_info* owner_type = nullptr;
};

// A property whose value type V was checked once, for objects of a class that
// is known only at run time: what typed_property is when the class is a
// class_info. Each access costs what it costs on a typed_property, and V
// must be exactly the property's value type. Get one from
// bind_property<V>(cls, p) and keep it; it is cheap to copy. An empty one
// tests false. It lives no longer than `p`, and no longer than the
// registration of `cls`.
template<class V>
class bound_property {
	static_assert(aux::is_plain_value<V>::value, "V must be a plain value type: no const, volatile or reference");
public:
	bound_property() = default;

	// Empty when `cls` or `p` is empty, V is not the value type of `p`, or
	// `cls` is neither the class `p` was registered for nor registered as
	// derived from it.
	bound_property(const class_info& cls, const property& p) {
		const prop_holder_v<V>* h = p.template holder_as<V>();
		const class_record_t* rec = cls.record();
		if (!h || !rec) return;
		std::size_t length = 0;
		if (!aux::upcast_path(rec, p.owner_type, steps, max_steps, length, &record)) return;
		holder = h;
		step_count = length < static_cast<std::size_t>(max_steps) ? length : static_cast<std::size_t>(max_steps);
		if (length > static_cast<std::size_t>(max_steps)) owner_type = &p.owner_type; // the rest is searched from `record`
	}

	explicit operator bool() const { return holder != nullptr; }

	// True when set always fails.
	bool is_read_only() const { return !holder || holder->read_only; }

	// `object` must point to an object of the class given to bind_property:
	// nothing here can check it. Returns a value-initialised V when this is
	// empty or `object` is null.
	V get(const void* object) const {
		const void* source = adjust(object);
		return source ? holder->get_value(source) : V();
	}

	// Returns true only when the value was written.
	bool set(void* object, const V& value) const {
		void* target = const_cast<void*>(adjust(object));
		return target ? holder->set_value(target, value) : false;
	}

private:
	const void* adjust(const void* object) const {
		if (!holder || !object) return nullptr;
		const void* p = object;
		for (std::size_t i = 0; i < step_count; ++i) p = steps[i](p);
		return owner_type ? aux::upcast(record, *owner_type, p) : p;
	}

	enum { max_steps = 4 };

	const prop_holder_v<V>* holder = nullptr;
	// For a property of a base class: the conversions from the bound class
	// to that base, found once. For a base more than max_steps levels away,
	// the first max_steps are kept, and the rest of the way is searched for
	// on every access, from `record` to `owner_type`.
	aux::upcast_fn steps[max_steps] = {};
	std::size_t step_count = 0;
	const class_record_t* record = nullptr;
	const std::type_info* owner_type = nullptr;
};

// The accessor for property `p` on objects of class `cls`. See bound_property.
template<class V>
bound_property<V> bind_property(const class_info& cls, const property& p) {
	return bound_property<V>(cls, p);
}

inline const property& class_record_t::empty_property() {
	static const property empty_one(typeid(void_type), typeid(void), nullptr, nullptr);
	return empty_one;
}

template<class V>
bool object_ref::set(std::string_view name, V&& value) const { return type().get(name).set(*this, std::forward<V>(value)); }

template<class V>
bool object_ref::try_get(std::string_view name, V& out) const { return type().get(name).try_get(*this, out); }

template<class V>
V object_ref::get(std::string_view name) const { return type().get(name).template get<V>(*this); }

inline std::any object_ref::get_any(std::string_view name) const { return type().get(name).get_any(*this); }

inline bool object_ref::set_any(std::string_view name, const std::any& value) const { return type().get(name).set_any(*this, value); }

struct registry {
	typedef std::map<std::string, std::shared_ptr<property> > properties_t;

	typedef props::void_type void_type;
	typedef props::class_record_t class_record_t;

	// Registers properties of class C. Members and accessors inherited from a
	// base class are accepted and belong to C. Properties registered on a base
	// class are found through C once that base is named with base<B>().
	template<class C>
	class class_builder {
	public:
		explicit class_builder(class_record_t& rec) : rec(&rec) {}

		class_record_t& record() const { return *rec; }

		template<class B, class V>
		class_builder& prop(const char* name, V B::* ptr, bool read_only = false, const char* attribs = nullptr) {
			//TODO: check is nested property!
			static_assert(std::is_base_of<B, C>::value, "the member must belong to the registered class or one of its bases");
			V C::* own = ptr;
			return add(name, property::create<C, V>(own, read_only, name, attribs));
		}

		template<class B, class V>
		class_builder& prop(const char* name, V B::* ptr, const char* attribs) {
			return prop(name, ptr, false, attribs);
		}

		template<class B, class R, class A>
		class_builder& reg(const char* name, R (B::* getter)() const, void (B::* setter)(A), const char* attribs = nullptr) {
			static_assert(std::is_base_of<B, C>::value, "the accessors must belong to the registered class or one of its bases");
			R (C::* own_getter)() const = getter;
			void (C::* own_setter)(A) = setter;
			return add(name, property::create<C, R, A>(own_getter, own_setter, name, attribs));
		}

		template<class B, class R>
		class_builder& reg(const char* name, R (B::* getter)() const, const char* attribs = nullptr) {
			static_assert(std::is_base_of<B, C>::value, "the getter must belong to the registered class or one of its bases");
			R (C::* own_getter)() const = getter;
			return add(name, property::create<C, R>(own_getter, name, attribs));
		}

		template<class B>
		class_builder& base() {
			static_assert(std::is_base_of<B, C>::value, "not a base class of the registered class");
			class_record_t* base_rec = &registry::class_<B>().record();
			for (const class_record_t::base_t& b : rec->base_classes) {
				if (b.record == base_rec) return *this;
			}
			rec->base_classes.push_back({ base_rec,
				[](const void* p) -> const void* { return static_cast<const B*>(static_cast<const C*>(p)); } });
			return *this;
		}

	private:
		class_builder& add(const char* name, std::shared_ptr<property> p) {
			auto result = rec->properties.insert_or_assign(name ? name : "", std::move(p));
			auto entry = result.first;
			rec->index.set(entry->first, entry->second.get());
			const auto place = rec->ordered.begin() + std::distance(rec->properties.begin(), entry);
			if (result.second) rec->ordered.insert(place, { entry->first, name_index::hash(entry->first), entry->second.get() });
			else place->prop = entry->second.get();
			return *this;
		}

		class_record_t* rec;
	};

	typedef aux::types_t types_t;

	template<class T>
	static class_builder<T> class_() {
		class_record_t*& rec = aux::record_of<T>();
		if (!rec) {
			types_t& all = aux::types();
			const std::type_index key(typeid(T));
			auto it = all.find(key);
			if (it == all.end())
				it = all.emplace(key, std::make_shared<class_record_t>(typeid(T))).first;
			rec = it->second.get();
		}
		rec->registered = true;
		return class_builder<T>(*rec);
	}

	// The same, and gives the class a name that registry::find looks up. A
	// class has one name, and a name belongs to the class that took it last.
	template<class T>
	static class_builder<T> class_(const char* name) {
		class_builder<T> builder = class_<T>();
		aux::set_name(builder.record(), name ? name : "");
		return builder;
	}

	// What is registered for T; empty when T is not registered.
	template<class T>
	static class_info type_of() { return class_info(aux::record_of<T>()); }

	static class_info type_of(const std::type_info& ti) { return class_info(aux::find_record(ti)); }

	// The class registered under `name`; empty when there is none.
	static class_info find(std::string_view name) {
		const aux::names_t& all = aux::names();
		auto it = all.find(name);
		return it == all.end() ? class_info() : class_info(it->second);
	}

	static class_info find(const char* name) {
		return name ? find(std::string_view(name)) : class_info();
	}

	// Calls fn(class_info) for every registered class, named or not, in no particular order.
	template<class F>
	static void for_each_class(F&& fn) {
		for (const auto& entry : aux::types()) {
			if (entry.second->registered) fn(class_info(entry.second.get()));
		}
	}

	// Returns the property registered on T under `name`, or else the one a
	// base class of T registered. Returns an empty property, which tests false,
	// when T is not registered or nothing has that name.
	template<class T>
	static const property& get(const char* name) {
		if (!name) return class_record_t::empty_property();
		return get<T>(std::string_view(name));
	}

	template<class T>
	static const property& get(std::string_view name) {
		const class_record_t* rec = aux::record_of<T>();
		if (!rec) return class_record_t::empty_property();

		const property* p = aux::find_property(*rec, name);
		return p ? *p : class_record_t::empty_property();
	}

	// The property as a typed_property<T, V>: empty when there is none of that
	// name or V is not exactly its value type.
	template<class T, class V>
	static typed_property<T, V> get(std::string_view name) {
		return typed_property<T, V>(get<T>(name));
	}

	template<class T, class V>
	static typed_property<T, V> get(const char* name) {
		return typed_property<T, V>(get<T>(name));
	}

	template<class T, class V>
	static typed_property<T, V> get(hashed_name name) {
		return typed_property<T, V>(get<T>(name));
	}

	// The same for a name whose hash is already known, such as "value"_name.
	template<class T>
	static const property& get(hashed_name name) {
		const class_record_t* rec = aux::record_of<T>();
		if (!rec) return class_record_t::empty_property();

		const property* p = aux::find_property(*rec, name.text, name.hash);
		return p ? *p : class_record_t::empty_property();
	}

	// Calls fn(const property&) for every property get<T> can find: T's own in
	// name order, then those of its base classes in the order the bases were
	// registered. A name T registered hides the same name in a base. Does
	// nothing when T is not registered.
	template<class T, class F>
	static void for_each(F&& fn) {
		const class_record_t* rec = aux::record_of<T>();
		if (!rec) return;
		if (rec->base_classes.empty()) {
			for (const class_record_t::item_t& item : rec->ordered) fn(*item.prop);
			return;
		}
		aux::visited_t visited;
		aux::visit_properties(*rec, visited, fn);
	}

	// Removes every class, name, property and base class that was registered.
	// References returned by get() before this call are no longer valid.
	static void Clear() {
		aux::names().clear();
		for (auto& entry : aux::types()) {
			entry.second->name.clear();
			entry.second->registered = false;
			entry.second->index.clear();
			entry.second->ordered.clear();
			entry.second->properties.clear();
			entry.second->base_classes.clear();
		}
	}
};

// Registers T's properties before main() by calling the static T::reg().
// Derive from it:
//
//     class A : public props::auto_register<A> {
//     public:
//         static void reg() { props::registry::class_<A>().prop("x", &A::x); }
//     };
//
// The call is made only in a program that constructs an A somewhere.
template<class T>
struct auto_register {
	auto_register() { (void)&instance; }
private:
	struct registrator {
		registrator() { T::reg(); }
	};

	static const registrator instance;
};

template<class T>
const typename auto_register<T>::registrator auto_register<T>::instance;

} // namespace props
