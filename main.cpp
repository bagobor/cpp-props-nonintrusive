#include "props.h"

#include <iostream>
#include <functional>

inline void pl(const char* str) { std::cout << str << std::endl; }

struct base_a {
};

template<class T>
struct props_auto_reg {
public:
	typedef T _owner;
	props_auto_reg() { (void)&auto_reg; }
private:
	struct type_registrator {
		type_registrator() {
			_owner::reg();
		}
	};

	static const type_registrator auto_reg;
};

template<class T>
const typename props_auto_reg<T>::type_registrator props_auto_reg<T>::auto_reg;

class A : public base_a, public props_auto_reg<A>{
public:
	static void reg(){
		props::registry::class_<A>()
			.base<base_a>()
			.prop("uval", &A::uval)
			.prop("value", &A::value, false, "min=0;max=10;default=5;step=1;editor=1")
			.reg("bvalue", &A::get, &A::set)
			.reg("cvalue", &A::cget)
			.prop("dvalue", &A::dvalue, true)
			.prop("const_value", &A::const_value);
	}
	A() :uval(0), value(-1), bvalue(0), cvalue(0), dvalue(0), const_value(10.0f){
	}
	
private:
	void set(int i) {
		pl("set value");
		bvalue = i;
	}
	int get() const {
		return bvalue;
	}
	int cget() const { return cvalue; }

	unsigned int uval;
	int value, bvalue, cvalue, dvalue;
	const float const_value;
};

// variant type for simple properties
// nested properties
// inheritance

void test_props()
{
	//const props::property& p = props::registry::get<A>("value");
	auto& p = props::registry::get<A>("value");

	if (!p) return;

	A a;
	p.set(&a, 2);
	p.set(&a, "5");

	std::string svalue = p.get<A, std::string>(&a);
	int ivalue = p.get<A, int>(&a);
	std::cout << "value: " << svalue << " / " << ivalue << std::endl;

	const props::property& pc = props::registry::get<A>("const_value");
	if (!pc) return;
	float const_value = pc.get<A, float>(&a);
	std::cout << "const_value: " << const_value << std::endl;

	const props::property& pb = props::registry::get<A>("bvalue");
	pb.set(&a, 5);
	int bv = pb.get<A, int>(&a);
	std::cout << "bvalue: " << bv << std::endl;

	props::registry::Clear();
}

//struct Test {
//	int foo() {
//		using namespace std;
//		cout << "Test::foo() \n";
//		return 5;
//	}
//};

int main()
{
	//Test test; test.foo();

	//std::function<int(Test*)> mt = &Test::foo;
	//mt(&test);

	test_props();

	return 0;
}
