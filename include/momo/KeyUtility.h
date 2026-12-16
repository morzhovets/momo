/**********************************************************\

  This file is part of the
  https://github.com/morzhovets/momo
  project, distributed under the MIT License. See
  https://github.com/morzhovets/momo/blob/branch_cpp11/LICENSE
  for details.

  momo/KeyUtility.h

  namespace momo:
    struct IsFastNothrowHashable
    struct IsFastComparable
    struct HashCoder

\**********************************************************/

#ifndef MOMO_INCLUDE_GUARD_KEY_UTILITY
#define MOMO_INCLUDE_GUARD_KEY_UTILITY

#include "Utility.h"

namespace momo
{

template<typename Key>
struct IsFastNothrowHashable : public internal::BoolConstant<MOMO_IS_FAST_NOTHROW_HASHABLE(Key)>
{
};

template<typename Key>
struct IsFastComparable : public internal::BoolConstant<MOMO_IS_FAST_COMPARABLE(Key)>
{
};

template<typename Key,
	typename Result = size_t>
struct HashCoder : private std::hash<Key>
{
	Result operator()(const Key& key) const
		noexcept(noexcept(std::declval<const std::hash<Key>&>()(key))
			|| IsFastNothrowHashable<Key>::value)	// c++14
	{
		return static_cast<Result>(std::hash<Key>::operator()(key));
	}
};

#ifdef MOMO_HASH_CODER
template<typename Key>
struct HashCoder<Key, decltype(MOMO_HASH_CODER(std::declval<const Key&>()))>
{
	decltype(MOMO_HASH_CODER(std::declval<const Key&>())) operator()(const Key& key) const
		noexcept(noexcept(MOMO_HASH_CODER(key)) || IsFastNothrowHashable<Key>::value)
	{
		return MOMO_HASH_CODER(key);
	}
};
#endif

namespace internal
{
	class HashMixer
	{
	public:
		// Constant from https://jonkagstrom.com/mx3/mx3_rev2.html
		constexpr static uint64_t mixMult64 = 0x0E9846AF9B1A615Dull;

	private:
		constexpr static uint64_t fnvBasis64 = 0xCBF29CE484222325ull;
		constexpr static uint64_t fnvPrime64 = 0x100000001B3ull;
		constexpr static uint64_t maskHalf64 = (uint64_t{1} << 32) - 1;

	public:
		template<bool doXorShift, typename UInt>
		static size_t MixFast(size_t hashCode, UInt mult) noexcept
		{
			uint64_t hashCode64 = hashCode;
			if MOMO_CONSTEXPR_IF (doXorShift && sizeof(size_t) == 8)
				hashCode64 ^= hashCode64 >> 31;
			hashCode64 *= mult;
			if MOMO_CONSTEXPR_IF (doXorShift && sizeof(size_t) == 4)
				hashCode64 ^= hashCode64 >> 32;
			return static_cast<size_t>(hashCode64);
		}

		static constexpr uint64_t MixConst64(uint64_t hashCode64) noexcept
		{
			return pvXorShift64(pvMult64(pvXorShift64(pvMult64(pvXorShift64(
				hashCode64, 32), mixMult64), 32), mixMult64), 28);	// c++11
		}

		static constexpr uint64_t GetHashCodeConst64(const char* str) noexcept
		{
			return MixConst64(pvGetHashCode64(str));
		}

	private:
		static constexpr uint64_t pvXorShift64(uint64_t value, size_t shift) noexcept
		{
			return value ^ (value >> shift);
		}

		static constexpr uint64_t pvMult64(uint64_t value1, uint64_t value2) noexcept
		{
			// Avoid C4307 (integral constant overflow) for _MSC_VER < 1939
			return (((value1 & maskHalf64) * (value2 & maskHalf64)) & maskHalf64)
				+ (((value1 & maskHalf64) * (value2 >> 32)
					+ (value1 >> 32) * (value2 & maskHalf64)
					+ (((value1 & maskHalf64) * (value2 & maskHalf64)) >> 32)) << 32);
		}

		static constexpr uint64_t pvGetHashCode64(const char* str) noexcept
		{
			// Fowler-Noll-Vo hash function (1a)
#if MOMO_CONSTEXPR_VERSION < 201304L	// c++11
			return pvGetHashCode64(str, fnvBasis64);
#else
			uint64_t hashCode = fnvBasis64;
			for (const char* p = str; *p != '\0'; ++p)
				hashCode = pvAccumulate64(hashCode, *p);
			return hashCode;
#endif
		}

		static constexpr uint64_t pvGetHashCode64(const char* str, uint64_t hashCode64) noexcept
		{
			return (*str == '\0') ? hashCode64
				: pvGetHashCode64(str + 1, pvAccumulate64(hashCode64, *str));
		}

		static constexpr uint64_t pvAccumulate64(uint64_t hashCode64, char c) noexcept
		{
			return pvMult64(hashCode64 ^ uint64_t{static_cast<unsigned char>(c)}, fnvPrime64);
		}
	};

	class CompareHelper
	{
	public:
		template<typename KeyArg1, typename KeyArg2>
		static EnableIf<!std::is_pointer<KeyArg1>::value || !std::is_pointer<KeyArg2>::value,
		bool> IsLess(const KeyArg1& key1, const KeyArg2& key2)
		{
			return key1 < key2;
		}

		template<typename KeyArg1, typename KeyArg2>
		static EnableIf<std::is_pointer<KeyArg1>::value && std::is_pointer<KeyArg2>::value,
		bool> IsLess(const KeyArg1& key1, const KeyArg2& key2) noexcept
		{
			return std::less<typename std::common_type<KeyArg1, KeyArg2>::type>()(key1, key2);	// c++11
		}
	};
}

} // namespace momo

#endif // MOMO_INCLUDE_GUARD_KEY_UTILITY
