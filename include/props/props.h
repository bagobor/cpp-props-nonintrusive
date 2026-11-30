#pragma once

// Requires C++17.

#include <cerrno>
#include <cstdlib>
#include <functional>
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
#include <unordered_map>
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

	// Text form of a value. Numbers round-trip exactly through from_text;
	// char types are a single character; bool is "1"/"0". A type with no
	// text form gives an empty string.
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

	// Parses the whole of `s` into `out`. Returns false, leaving `out`
	// untouched, when `s` is not exactly one value of type T: empty or
	// malformed text, trailing characters, or a number T cannot hold.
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
		} else if constexpr (std::is_default_constructible_v<T> && is_istreamable<T>::value) {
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

	// The same properties by hashed name, for lookup. The keys point into the
	// names held by `properties`. registry::class_builder keeps the two in
	// step; code that changes `properties` itself must do the same.
	std::unordered_map<std::string_view, const property*> index;

	const property* find(std::string_view name) const {
		auto it = index.find(name);
		return it == index.end() ? nullptr : it->second;
	}
	const std::type_info& ti;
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

		bool has_name(const std::string& name) const {
			for (std::size_t i = 0; i < count; ++i) {
				if (at(i)->find(name)) return true;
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
		for (const auto& entry : rec.properties) {
			if (!visited.has_name(entry.first)) fn(*entry.second);
		}
		visited.add(&rec);
		for (const class_record_t::base_t& b : rec.base_classes) {
			visit_properties(*b.record, visited, fn);
		}
	}

	// Finds a property by name in `rec`, then in its base classes in the order
	// they were registered. Returns null when there is none.
	inline const property* find_property(const class_record_t& rec, std::string_view name) {
		if (const property* own = rec.find(name)) return own;
		for (const class_record_t::base_t& b : rec.base_classes) {
			if (const property* found = find_property(*b.record, name)) return found;
		}
		return nullptr;
	}
}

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
		void* target = const_cast<void*>(owner_ptr(owner));
		if (!target) return false;
		if (typeid(value_t) == value_type) {
			const prop_holder_v<value_t>* h = static_cast<const prop_holder_v<value_t>*>(holder.get());
			return h->set_value(target, v);
		}
		return holder->from_string(target, aux::to_text(v));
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
		const void* source = owner_ptr(owner);
		if (!source) return false;
		if (typeid(V) == value_type) {
			const prop_holder_v<V>* h = static_cast<const prop_holder_v<V>*>(holder.get());
			out = h->get_value(source);
			return true;
		}
		return aux::from_text(holder->to_string(source), out);
	}

	const std::type_info& owner_type;
	const std::type_info& value_type;

	explicit operator bool() const { return holder != nullptr; }

	// True when set always fails: the property is empty, a const member, getter-only, or registered read-only.
	bool is_read_only() const { return !holder || holder->read_only; }

	std::string name;
	std::string atributes;
	prop_holder::data_type_t data_type;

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

	std::unique_ptr<prop_holder> holder;
};

inline const property& class_record_t::empty_property() {
	static const property empty_one(typeid(void_type), typeid(void), nullptr, nullptr);
	return empty_one;
}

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
			auto entry = rec->properties.insert_or_assign(name ? name : "", std::move(p)).first;
			rec->index[entry->first] = entry->second.get();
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
		return class_builder<T>(*rec);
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

	// Calls fn(const property&) for every property get<T> can find: T's own in
	// name order, then those of its base classes in the order the bases were
	// registered. A name T registered hides the same name in a base. Does
	// nothing when T is not registered.
	template<class T, class F>
	static void for_each(F&& fn) {
		const class_record_t* rec = aux::record_of<T>();
		if (!rec) return;
		if (rec->base_classes.empty()) {
			for (const auto& entry : rec->properties) fn(*entry.second);
			return;
		}
		aux::visited_t visited;
		aux::visit_properties(*rec, visited, fn);
	}

	// Removes every property and base class that was registered. References
	// returned by get() before this call are no longer valid.
	static void Clear() {
		for (auto& entry : aux::types()) {
			entry.second->index.clear();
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
