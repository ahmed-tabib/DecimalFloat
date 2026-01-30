#pragma once

#include <bit>
#include <limits>
#include <string>

template<typename T>
static constexpr T pow_10_constexpr(T x) {
	T res = 1;
	for (T i = 0; i < x; i++) {
		res *= 10;
	}
	return res;
}

template<typename T>
static inline T pow_10_simple(T x) {
	T res = 1;
	for (T i = 0; i < x; i++) {
		res *= 10;
	}
	return res;
}

static inline int64_t pow_10(int64_t x) {
	constexpr int64_t lut[11] = {
		1,
		10,
		100,
		1000,
		10000,
		100000,
		1000000,
		10000000,
		100000000,
		1000000000,
		10000000000
	};

	if (x < 0) [[unlikely]] return 0;
	if (x < 10) [[likely]] return lut[x];
	else [[unlikely]] return pow_10_simple(x);
}

template<typename T>
static constexpr uint32_t max_digits() {
	T m = (std::numeric_limits<T>::max)();

	uint32_t digit_count = 0;
	while (m)
	{
		digit_count++;
		m /= 10;
	}

	return digit_count;
}

inline uint32_t digit_count(mantissa_t n) {
	uint64_t x = (n < 0) ? -n : n;
	return ((std::bit_width(x) * 1233) >> 12) + 1;
}

inline bool will_add_overflow(mantissa_t a, mantissa_t b) {
	if (b > 0 && a > (std::numeric_limits<mantissa_t>::max)() - b) return true;
	if (b < 0 && a < (std::numeric_limits<mantissa_t>::min)() - b) return true;
	return false;
}

inline bool will_mul_overflow(mantissa_t a, mantissa_t b) {
	// Handle zero early
	if (a == 0 || b == 0) return false;

	// Handle INT64_MIN edge case
	if (a == (std::numeric_limits<mantissa_t>::min)() && b == -1) return true;
	if (b == (std::numeric_limits<mantissa_t>::min)() && a == -1) return true;

	int64_t result = a * b;
	return result / b != a;
}

template <typename exponent_t, typename mantissa_t>
class DecimalFloat
{
public:
	DecimalFloat() : m_exponent(0), m_mantissa(0) {}
	DecimalFloat(exponent_t e, mantissa_t m) noexcept : m_exponent(e), m_mantissa(m) { reduce(); }
	DecimalFloat(int64_t n) : m_exponent(0), m_mantissa(n) { reduce(); }
	DecimalFloat(std::string s)
	{
		int multiplier = 1;
		if (*s.begin() == '-') {
			multiplier = -1;
			s.erase(s.begin());
		}

		// remove leading zeros (including last zero before decimal point)
		while (s.size() > 0 && *s.begin() == '0')
			s.erase(s.begin());

		size_t dp_pos = s.find('.');

		if (dp_pos != std::string::npos) {
			// remove trailing zeros after decimal point
			while (s.size() > 0 && *(s.end() - 1) == '0')
				s.erase((s.end() - 1));

			// take "1.0000", we remove the trailing zeros, we have "1.", we remove the ".", but there's still
			// the issue with the exponent, so we act as if we never had a decimal point in the first place.
			if (s.size() > 0 && *(s.end() - 1) == '.') {
				s.erase((s.end() - 1));
				dp_pos = std::string::npos;
			}
			else {
				s.erase(s.begin() + dp_pos);
			}

		}

		// remove trailing zeros before the decimal point (there is none here), while increasing the exponent.
		// we do this before turning it into an integer because the number represented by the string
		// may exceed the int64 capacity. E.g. 1 * 10^21 could easily be represented by this class,
		// but if we parse a string containing "1" followed by 21 "0", we'll exceed capacity.
		// This only happens when dp_pos == npos, so no worry about iterators getting invalidated.
		m_exponent = 0;
		while (s.size() > 0 && *(s.end() - 1) == '0' && m_exponent < (std::numeric_limits<exponent_t>::max)()) {
			s.erase((s.end() - 1));
			m_exponent++;
		}

		m_mantissa = (s.size() > 0) ? std::stoll(s) * multiplier : 0;

		if (m_mantissa) {
			if (dp_pos != std::string::npos) {
				m_exponent += static_cast<exponent_t>(dp_pos - s.size());
			}
		}
		else {
			m_exponent = 0;
		}
	}

	mantissa_t get_mantissa() const { return m_mantissa; }
	exponent_t get_exponent() const { return m_exponent; }
	void set_mantissa(mantissa_t m) { m_mantissa = m; }
	void set_exponent(exponent_t e) { m_exponent = e; }

	inline size_t to_chars(char* buffer) const
	{
		char* it = buffer;

		exponent_t e = m_exponent;
		mantissa_t m = m_mantissa;

		if (m < 0) [[unlikely]] {
			*it++ = '-';
			m = -m;
		}

		uint32_t digit_count = 0;
		char reverse_digits[max_digits<mantissa_t>() + 1];
		do {
			reverse_digits[digit_count++] = '0' + (m % 10);
			m /= 10;
		} while (m);

		if (e < 0) {
			uint32_t pos = 0;
			int32_t num_zeros = -e - digit_count + 1;
			uint32_t decimal_point_pos = (num_zeros > 0) ? 1 : digit_count + e;

			while (num_zeros > 0) {
				if (pos == decimal_point_pos)
					*it++ = '.';

				*it++ = '0';
				pos++;
				num_zeros--;
			}

			while (digit_count) {
				if (pos == decimal_point_pos)
					*it++ = '.';
				*it++ = reverse_digits[--digit_count];
				pos++;
			}
		}
		else {
			while (digit_count) {
				*it++ = reverse_digits[--digit_count];
			}
			while (e) {
				*it++ = '0';
				e--;
			}
		}

		return it - buffer;
	}

	inline std::string to_string() const
	{
		std::string str;
		constexpr uint32_t expected_str_size = max_digits<mantissa_t>() + 3;
		str.reserve(expected_str_size); // Max digits + '.' + '-' + null termination

		exponent_t e = m_exponent;
		mantissa_t m = m_mantissa;

		if (m < 0) [[unlikely]] {
			str.push_back('-');
			m = -m;
		}

		uint32_t digit_count = 0;
		char reverse_digits[max_digits<mantissa_t>() + 1];
		do {
			reverse_digits[digit_count++] = '0' + (m % 10);
			m /= 10;
		} while (m);

		if (e < 0) {
			uint32_t pos = 0;
			int32_t num_zeros = -e - digit_count + 1;
			uint32_t decimal_point_pos = (num_zeros > 0) ? 1 : digit_count + e;

			while (num_zeros > 0) {
				if (pos == decimal_point_pos)
					str.push_back('.');

				str.push_back('0');
				pos++;
				num_zeros--;
			}

			while (digit_count) {
				if (pos == decimal_point_pos)
					str.push_back('.');
				str.push_back(reverse_digits[--digit_count]);
				pos++;
			}
		}
		else {
			while (digit_count) {
				str.push_back(reverse_digits[--digit_count]);
			}
			while (e) {
				str.push_back('0');
				e--;
			}
		}

		return str;
	}

	inline std::string to_sci_notation() const {
		return std::to_string(m_mantissa) + "e" + std::to_string(m_exponent);
	}

	friend inline bool operator==(DecimalFloat a, DecimalFloat b) {
		align_exp(a, b);
		return a.m_mantissa == b.m_mantissa;
	}

	friend inline bool operator<(DecimalFloat a, DecimalFloat b) {
		align_exp(a, b);
		return a.m_mantissa < b.m_mantissa;
	}

	friend inline bool operator>(DecimalFloat a, DecimalFloat b) {
		align_exp(a, b);
		return a.m_mantissa > b.m_mantissa;
	}

	friend inline DecimalFloat operator+(DecimalFloat a, DecimalFloat b) {
		align_exp(a, b);

		if (will_add_overflow(a.m_mantissa, b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() - 2;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}

		DecimalFloat res = DecimalFloat(a.m_exponent, a.m_mantissa + b.m_mantissa);
		res.reduce();
		return res;
	}

	friend inline DecimalFloat& operator+=(DecimalFloat& a, DecimalFloat b) {
		align_exp(a, b);

		if (will_add_overflow(a.m_mantissa, b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() - 2;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}
		a.m_mantissa += b.m_mantissa;
		a.reduce();
		return a;
	}

	friend inline DecimalFloat operator-(DecimalFloat a, DecimalFloat b) {
		align_exp(a, b);

		if (will_add_overflow(a.m_mantissa, -b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() - 2;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}

		DecimalFloat res = DecimalFloat(a.m_exponent, a.m_mantissa - b.m_mantissa);
		res.reduce();
		return res;
	}

	friend inline DecimalFloat& operator-=(DecimalFloat& a, DecimalFloat b) {
		align_exp(a, b);

		if (will_add_overflow(a.m_mantissa, -b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() - 2;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}

		a.m_mantissa -= b.m_mantissa;
		a.reduce();
		return a;
	}

	friend inline DecimalFloat operator*(DecimalFloat a, DecimalFloat b) {
		if (will_mul_overflow(a.m_mantissa, b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() / 2 - 1;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}

		DecimalFloat res = DecimalFloat(a.m_exponent + b.m_exponent, a.m_mantissa * b.m_mantissa);
		res.reduce();
		return res;
	}

	friend inline DecimalFloat& operator*=(DecimalFloat& a, DecimalFloat b) {
		if (will_mul_overflow(a.m_mantissa, b.m_mantissa)) {
			constexpr uint32_t md = max_digits<mantissa_t>() / 2 - 1;
			a.reduce_mantissa_digit_count(md);
			b.reduce_mantissa_digit_count(md);
		}
		a.m_exponent += b.m_exponent;
		a.m_mantissa *= b.m_mantissa;
		a.reduce();
		return a;
	}

	friend inline DecimalFloat operator/(DecimalFloat a, DecimalFloat b) {
		return a * DecimalFloat::inverse(b);
	}

	friend inline DecimalFloat& operator/=(DecimalFloat& a, DecimalFloat b) {
		a *= DecimalFloat::inverse(b);
		return a;
	}

private:
	mantissa_t m_mantissa;
	exponent_t m_exponent;

	inline void reduce_mantissa_digit_count(uint32_t dc) {
		uint32_t mantissa_digit_count = digit_count(m_mantissa);
		int32_t iterations = (int32_t)mantissa_digit_count - (int32_t)dc;

		for (int32_t i = 0; i < iterations; i++) {
			m_mantissa = (m_mantissa + 5) / 10;
			m_exponent++;
		}
	}

public:
	inline void round(uint32_t decimal_places)
	{
		int32_t dp = decimal_places;
		while (m_exponent < -dp) {
			if (m_mantissa % 10 >= 5)
				m_mantissa += 10;

			m_mantissa /= 10;
			m_exponent++;
		}
	}

	inline void truncate(uint32_t decimal_places)
	{
		int32_t dp = decimal_places;
		while (m_exponent < -dp) {
			m_mantissa /= 10;
			m_exponent++;
		}
	}

	inline void truncate() {
		truncate(0);
	}

	inline void reduce()
	{
		while (m_mantissa && m_mantissa % 10 == 0) {
			m_mantissa /= 10;
			m_exponent++;
		}
	}

	static inline void align_exp(DecimalFloat& a, DecimalFloat& b)
	{
		constexpr uint32_t md = max_digits<mantissa_t>();
		exponent_t exponent_diff;
		if (a.m_exponent > b.m_exponent) {
			exponent_diff = a.m_exponent - b.m_exponent;
			// we will multiply a's mantissa by 10^diff to preserve as much accuracy as possible,
			// but that may cause overflow depending on the mantissa, so what's the maximum exponent decrease we can do?
			exponent_t max_exponent_decrease = md - digit_count(a.m_mantissa);
			// decrease by 1 as a safety margin, max for int64_t is 19 digits, but some 18 digit numbers multiplied by 10 result in overflow
			// because 19 digit max isn't all 9's, it's ~92*10^17, so an 18 digit number that's all 9's multiplied by 10 will result in overflow.
			if (max_exponent_decrease)
				--max_exponent_decrease;

			exponent_t a_exponent_decrease = (max_exponent_decrease < exponent_diff) ? max_exponent_decrease : exponent_diff;
			exponent_t b_exponent_increase = exponent_diff - a_exponent_decrease;

			a.m_exponent -= a_exponent_decrease;
			a.m_mantissa *= pow_10(a_exponent_decrease);

			b.m_exponent += b_exponent_increase;
			b.m_mantissa /= pow_10(b_exponent_increase);
		}
		else {
			exponent_diff = b.m_exponent - a.m_exponent;

			exponent_t max_exponent_decrease = md - digit_count(b.m_mantissa);
			if (max_exponent_decrease)
				--max_exponent_decrease;

			exponent_t b_exponent_decrease = (max_exponent_decrease < exponent_diff) ? max_exponent_decrease : exponent_diff;
			exponent_t a_exponent_increase = exponent_diff - b_exponent_decrease;

			b.m_exponent -= b_exponent_decrease;
			b.m_mantissa *= pow_10(b_exponent_decrease);

			a.m_exponent += a_exponent_increase;
			a.m_mantissa /= pow_10(a_exponent_increase);
		}
	}

	static inline DecimalFloat inverse(const DecimalFloat& n)
	{
		constexpr exponent_t biggest_exp = max_digits<mantissa_t>() - 1;
		constexpr mantissa_t biggest_pow_10 = pow_10_constexpr<mantissa_t>(biggest_exp);

		DecimalFloat res = DecimalFloat(-biggest_exp - n.m_exponent, biggest_pow_10 / n.m_mantissa);
		res.reduce();
		return res;
	}
};

