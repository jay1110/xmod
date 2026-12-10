#ifndef GAME_XP_SCORE_H
#define GAME_XP_SCORE_H

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace xpScore {

// Inspect the saved IEEE-754 value before using it. Builds with -ffast-math
// may assume std::isfinite is true for every floating-point argument.
inline bool finite(const float &points) {
	std::uint32_t bits;
	static_assert(sizeof(bits) == sizeof(points), "XP saves use binary32");
	std::memcpy(&bits, &points, sizeof(bits));
	return (bits & 0x7f800000u) != 0x7f800000u;
}

inline int bounded(double total) {
	std::uint64_t bits;
	static_assert(sizeof(bits) == sizeof(total), "XP totals use binary64");
	std::memcpy(&bits, &total, sizeof(bits));
	if ((bits & 0x7fffffffffffffffULL) > 0x7ff0000000000000ULL) return 0;
	if (total >= INT_MAX) return INT_MAX;
	if (total <= INT_MIN) return INT_MIN;
	return static_cast<int>(total);
}

inline float add(float current, double delta) {
	const double result = (finite(current) ? static_cast<double>(current) : 0.0) + delta;
	return result > FLT_MAX ? FLT_MAX : result < -FLT_MAX ? -FLT_MAX : static_cast<float>(result);
}

template <std::size_t N>
inline int total(const float (&points)[N]) {
	double terms[N];
	bool large = false;
	for (std::size_t i = 0; i < N; ++i) {
		terms[i] = finite(points[i]) ? std::trunc(static_cast<double>(points[i])) : 0.0;
		large |= std::fabs(terms[i]) >= static_cast<double>(1ULL << 50);
	}
	// With extreme old saves, cancel large opposing amounts before adding
	// small skills. Otherwise +FLT_MAX, +1, -FLT_MAX loses the single XP.
	if (large) {
		std::sort(terms, terms + N, [](double a, double b) { return std::fabs(a) > std::fabs(b); });
		// Optimized game builds normally reassociate and vectorize reductions.
		volatile double ordered = 0.0;
		for (double term : terms) ordered = ordered + term;
		return bounded(ordered);
	}
	double sum = 0;
	for (double term : terms) sum += term;
	return bounded(sum);
}

}
#endif
