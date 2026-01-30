# DecimalFloat

A single-header C++ library implementing **decimal floating-point numbers** using a `(mantissa × 10^exponent)` representation.

This exists as a middle ground between high-performance low-precision float and low-performance high-precision bignum libraries.

It is fast, header-only, constexpr-friendly in places, and intentionally opinionated.

## What this is

`DecimalFloat<exponent_t, mantissa_t>` represents numbers in base-10 scientific notation:

```
value = mantissa × 10^exponent
```

The mantissa is stored as an integer type, and the exponent is stored separately. The class automatically normalizes values by removing trailing zeros from the mantissa.

This makes it suitable for:

* Financial calculations
* Decimal serialization / deserialization
* Human-facing numeric values
* Situations where `0.1 + 0.2` should be exactly `0.3`

## What this is not

* Arbitrary-precision math
* IEEE-754 compliant
* Correctly rounded for all edge cases
* A replacement for `double` in numeric simulations

Precision is **bounded by the mantissa type**, and overflow is handled by **precision reduction**, not exceptions or UB.

If you want exact rationals or infinite precision, this is not the right tool.

## Features

* Header-only, no dependencies beyond the standard library
* Decimal (base-10) arithmetic
* Automatic normalization
* String parsing and formatting
* Arithmetic operators: `+ - * /`
* Comparisons: `== < >`
* Rounding and truncation
* Overflow-aware arithmetic with graceful precision loss
* No heap allocations in arithmetic paths

## Basic usage

```cpp
#include "decimal_float.hpp"

using Dec = DecimalFloat<int32_t, int64_t>;

Dec a(123);                 // 123
Dec b("45.67");             // 45.67
Dec c = a + b;              // 168.67

std::string s = c.to_string();      // "168.67"
std::string sci = c.to_sci_notation(); // "16867e-2"
```

## Construction

You can construct a `DecimalFloat` from:

```cpp
DecimalFloat(e, m);     // explicit exponent and mantissa
DecimalFloat(int64_t);  // integer
DecimalFloat(std::string); // decimal string
```

String parsing supports:

* Optional leading `-`
* Optional decimal point
* Leading and trailing zeros

Examples:

```cpp
Dec("00123.4500")  // normalized to 12345e-2
Dec("1.000")       // normalized to 1
Dec("-0.010")      // normalized to -1e-2
```

Scientific notation input (`1e5`) is intentionally **not** supported.

## Arithmetic behavior

Arithmetic aligns exponents before operating. If an operation risks overflowing the mantissa:

* Precision is reduced by trimming digits
* The exponent is adjusted accordingly
* The result remains numerically reasonable instead of exploding

This is deliberate. Silent precision loss is preferred over undefined behavior.

Example:

```cpp
Dec a("999999999999999999");
Dec b("999999999999999999");

Dec c = a + b; // precision reduced, still sane
```

## Rounding and truncation

```cpp
Dec x("123.45678");

x.round(2);     // 123.46
x.truncate(2);  // 123.45
x.truncate();   // truncate to integer
```

## Output

Two output formats are provided:

```cpp
to_string()        // standard decimal string
to_sci_notation() // mantissa + "e" + exponent
```

`to_chars()` is also available for allocation-free formatting into a buffer.

## Template parameters

```cpp
DecimalFloat<exponent_t, mantissa_t>
```

Typical choices:

```cpp
using Dec = DecimalFloat<int32_t, int64_t>;
```

* `mantissa_t` controls precision
* `exponent_t` controls scale range

## Design notes

* Base-10 math throughout
* Normalization removes trailing zeros aggressively
* Overflow checks are explicit and conservative
* No exceptions
* No NaN, infinity, or signaling states
