# Benchmarks

Reading and writing one `int` member, done four ways:

- **Direct**: plain member access, the lower bound.
- **Table**: a hand-written `unordered_map<string, std::function>` table.
- **Props**: this library.
- **EnTT**: `entt::meta` from [EnTT](https://github.com/skypjack/entt) 3.14.

"Cached" means the property was looked up once, outside the loop. "ByName" means every iteration looks it up by name first.

## Run

```sh
cmake --preset bench
cmake --build --preset bench
./build/bench/benchmarks/props-benchmarks
```

Configuring downloads Google Benchmark 1.9.1 and EnTT 3.14.0. Pass `-DPROPS_BENCHMARK_ENTT=OFF` to leave EnTT out. Use `--benchmark_filter=<regex>` to run a subset.

## Sample results

Apple M5 (MacBook Air), Apple Clang 21, `-O3`, CPU time per operation, median of five runs. The machine was busy during the run, so read these as rough proportions, not exact figures. Run the benchmarks on your own machine before drawing conclusions.

| Benchmark | CPU time |
| --- | ---: |
| `Get_Direct` | 0.4 ns |
| `Get_Table_Cached` | 1.2 ns |
| `Get_Props_Cached` | 4.5 ns |
| `Get_Props_Cached_AsString` | 11 ns |
| `Get_Props_Cached_Inherited` | 14 ns |
| `Get_Table_ByName` | 22 ns |
| `Get_Props_ByName` | 30 ns |
| `Get_EnTT_Cached` | 64 ns |
| `Get_EnTT_ByName` | 80 ns |
| `Set_Direct` | 0.4 ns |
| `Set_Table_Cached` | 1.2 ns |
| `Set_Props_Cached` | 5.3 ns |
| `Set_Props_Cached_FromString` | 23 ns |
| `Set_Props_ByName` | 31 ns |
| `Set_EnTT_Cached` | 100 ns |
| `Lookup_EnTT` | 16 ns |
| `Lookup_Props` | 27 ns |
| `Lookup_Props_Missing` | 38 ns |
| `ForEach_Props` (10 properties) | 528 ns |

## What the numbers say

- A cached property costs a few nanoseconds per access: two `type_info` comparisons and one virtual call. Keep the reference `registry::get` returns when the access is in a loop.
- Lookup by name is the expensive part, about 27 ns. It builds a `std::string` from the name and searches two ordered maps.
- A property registered on a base class costs about three times more than one registered on the class itself, because each access finds the class record again to adjust the pointer.
- `for_each` allocates a set of the names it has visited on every call.
- EnTT looks up a name faster, because the name is hashed at compile time, but its get and set are slower here. They go through `meta_any`, which does more than this library does: it can hold any type, convert between them, and call functions. The EnTT side uses the documented calls and has not been tuned.
