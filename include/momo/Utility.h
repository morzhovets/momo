/**********************************************************\

  This file is part of the
  https://github.com/morzhovets/momo
  project, distributed under the MIT License. See
  https://github.com/morzhovets/momo/blob/master/LICENSE
  for details.

  momo/Utility.h

  namespace momo:
    enum class CheckMode
    enum class ExtraCheckMode

\**********************************************************/

#pragma once

#include "UserSettings.h"

#include <version>
#include <cstddef>
#include <memory>
#include <algorithm>
#include <functional>
#include <utility>
#include <new>
#include <iterator>
#include <exception>	//?
#include <stdexcept>
#include <type_traits>
#include <cstdint>
#include <array>
#include <tuple>
#include <initializer_list>
#include <concepts>
#include <compare>
#include <bit>
#include <ranges>	//?

#define MOMO_CHECK(expr) \
	do { \
		MOMO_ASSERT(Settings::checkMode != CheckMode::assertion || (expr)); \
		if constexpr (Settings::checkMode == CheckMode::exception) \
			MOMO_CHECK_EXCEPTION(expr); \
	} while (false)

#define MOMO_EXTRA_CHECK(expr) \
	MOMO_ASSERT(Settings::extraCheckMode != ExtraCheckMode::assertion || (expr))

#define MOMO_DECLARE_PROXY_FUNCTION(Class, Func) \
	template<typename RClass, typename... Args> \
	static decltype(auto) Func(RClass&& object, Args&&... args) \
		noexcept(noexcept((std::forward<RClass>(object).*&Class##Proxy::pt##Func) \
			(std::forward<Args>(args)...))) \
	{ \
		static_assert(std::is_same_v<Class, std::decay_t<RClass>>); \
		return (std::forward<RClass>(object).*&Class##Proxy::pt##Func) \
			(std::forward<Args>(args)...); \
	}

namespace momo
{

namespace internal
{
	template<typename Iterator, typename IteratorCategory>
	concept conceptIterator17 =
		std::is_base_of_v<IteratorCategory,
			typename std::iterator_traits<Iterator>::iterator_category>;

	template<typename Iterator>
	concept conceptRandomIterator17 = conceptIterator17<Iterator, std::random_access_iterator_tag>;

	template<typename Sentinel, typename Iterator>
	concept conceptSentinel =
		requires (Iterator begin, Sentinel end)
		{
			{ begin == end } -> std::convertible_to<bool>;
			{ begin != end } -> std::convertible_to<bool>;
		};

	template<typename RClass>
	concept conceptMutableThis = !std::is_const_v<std::remove_reference_t<RClass>>;

	template<typename Object,
		size_t maxSize = sizeof(void*)>
	concept conceptSmallAndTriviallyCopyable =
		std::is_trivially_destructible_v<Object> &&
		std::is_trivially_move_constructible_v<Object> &&
		std::is_trivially_copy_constructible_v<Object> &&
		sizeof(Object) <= maxSize;

	template<typename Object, typename RSrcObject>
	requires (!std::is_reference_v<Object>)
	using ConstLike = std::conditional_t<std::is_const_v<std::remove_reference_t<RSrcObject>>,
		const Object, Object>;

	struct Empty
	{
	};

	template<size_t size>
	struct UIntSelector;

	template<size_t size>
	requires (size == 1)
	struct UIntSelector<size>
	{
		typedef uint8_t UInt;
	};

	template<size_t size>
	requires (size == 2)
	struct UIntSelector<size>
	{
		typedef uint16_t UInt;
	};

	template<size_t size>
	requires (2 < size && size <= 4)
	struct UIntSelector<size>
	{
		typedef uint32_t UInt;
	};

	template<size_t size>
	requires (4 < size && size <= 8)
	struct UIntSelector<size>
	{
		typedef uint64_t UInt;
	};

	template<typename Class>
	class ProxyConstructor : public Class
	{
	public:
		template<typename... Args>
		explicit ProxyConstructor(Args&&... args)
			noexcept(std::is_nothrow_constructible_v<Class, Args&&...>)
			: Class(std::forward<Args>(args)...)
		{
		}
	};

	class MemCopyer
	{
	public:
		template<typename Object>
		requires (std::is_trivially_copyable_v<Object>)
		static void ToBuffer(Object object, void* buffer) noexcept
		{
			//CopyBuffer<sizeof(Object)>(&object, buffer);	// gcc perf
			MOMO_COPY_MEMORY(buffer, &object, sizeof(Object));
		}

		template<typename ResObject>
		requires (std::is_trivially_copyable_v<ResObject> &&
			std::is_nothrow_default_constructible_v<ResObject>)
		static ResObject FromBuffer(const void* buffer) noexcept
		{
			ResObject object{};
			//CopyBuffer<sizeof(ResObject)>(buffer, &object);	// gcc perf
			MOMO_COPY_MEMORY(&object, buffer, sizeof(ResObject));
			return object;
		}

		template<size_t size>
		static void CopyBuffer(const void* srcBuffer, void* dstBuffer) noexcept
		{
			static_assert(size > 0);
			MOMO_COPY_MEMORY(dstBuffer, srcBuffer, size);
		}

		static void CopyBuffer(const void* srcBuffer, void* dstBuffer, size_t size) noexcept
		{
			MOMO_ASSERT(size > 0);
			MOMO_COPY_MEMORY(dstBuffer, srcBuffer, size);
		}
	};

	class PtrCaster
	{
	public:
		template<typename Object>
		static uintptr_t ToUInt(Object* ptr) noexcept
		{
			return reinterpret_cast<uintptr_t>(ptr);
		}

		template<typename ResObject>
		static ResObject* FromUInt(uintptr_t intPtr) noexcept
		{
			return reinterpret_cast<ResObject*>(intPtr);
		}

		template<typename QObject,
			typename QByte = ConstLike<std::byte, QObject>>
		static QByte* ToBytePtr(QObject* ptr) noexcept
		{
			MOMO_ASSERT(ptr != nullptr);
			return MOMO_CAST_POINTER(QByte, ptr, false, false);
		}

		template<typename ResObject,
			bool isWithinLifetime = false,
			bool isSingleObject = false,
			typename QByte,
			typename QResObject = ConstLike<ResObject, QByte>>
		requires (std::is_same_v<std::byte, std::remove_const_t<QByte>> || std::is_void_v<QByte>)
		static QResObject* FromBytePtr(QByte* bytePtr) noexcept
		{
			MOMO_ASSERT(bytePtr != nullptr);
			if constexpr (std::is_same_v<std::byte, std::remove_const_t<QResObject>>
				|| std::is_void_v<QResObject>)
			{
				static_assert(!std::is_void_v<QResObject> || (!isWithinLifetime && !isSingleObject));
				return static_cast<QResObject*>(bytePtr);
			}
			else
			{
				return MOMO_CAST_POINTER(QResObject, bytePtr, isWithinLifetime, isSingleObject);
			}
		}
	};

	template<std::unsigned_integral TUInt = size_t>
	class UIntMath
	{
	public:
		typedef TUInt UInt;

		struct DivResult
		{
			UInt quotient;
			UInt remainder;
		};

	public:
		static constexpr UInt Min(UInt value1, UInt value2) noexcept
		{
			// `std::min` has some issues
			return (value1 < value2) ? value1 : value2;
		}

		static constexpr UInt Max(UInt value1, UInt value2) noexcept
		{
			// `std::max` has some issues
			return (value1 > value2) ? value1 : value2;
		}

		static constexpr UInt Ceil(UInt value, UInt mod) noexcept
		{
			return ((value + mod - 1) / mod) * mod;
		}

		template<std::forward_iterator Iterator, conceptSentinel<Iterator> Sentinel>
		static UInt Dist(Iterator begin, Sentinel end)
		{
			return static_cast<UInt>(std::ranges::distance(begin, end));
		}

		template<std::forward_iterator Iterator>
		static Iterator Next(Iterator iter, UInt dist)
		{
			return std::next(iter, static_cast<ptrdiff_t>(dist));
		}

		template<UInt mod>
		static DivResult DivByConst(UInt value) noexcept
		{
			DivResult result;
			result.quotient = value / mod;
			result.remainder = value - result.quotient * mod;
			return result;
		}

		static DivResult DivBySmall(UInt value, UInt mod) noexcept
		{
#ifdef MOMO_DIV_BY_SMALL_SWITCH
			switch (mod)
			{
#define MOMO_DIV_BY_SMALL_CASE(mod) case mod: return DivByConst<mod>(value);
				MOMO_DIV_BY_SMALL_SWITCH(MOMO_DIV_BY_SMALL_CASE)
#undef MOMO_DIV_BY_SMALL_CASE
			}
#endif
			DivResult result;
			result.quotient = value / mod;
			result.remainder = value % mod;
			return result;
		}
	};

	class BitMath
	{
	public:
		typedef size_t Word;

	private:
		constexpr static size_t wordBitSize = sizeof(Word) * 8;

	public:
		static constexpr size_t GetWordCount(size_t bitCount) noexcept
		{
			return (bitCount + wordBitSize - 1) / wordBitSize;
		}

		static bool GetBit(const Word* words, size_t bitIndex) noexcept
		{
			return (words[bitIndex / wordBitSize] & (Word{1} << (bitIndex % wordBitSize))) != 0;
		}

		static void SetBit(Word* words, size_t bitIndex) noexcept
		{
			words[bitIndex / wordBitSize] |= Word{1} << (bitIndex % wordBitSize);
		}

		static void ResetBit(Word* words, size_t bitIndex) noexcept
		{
			words[bitIndex / wordBitSize] &= ~(Word{1} << (bitIndex % wordBitSize));
		}
	};

	struct Const
	{
		constexpr static uintptr_t nullPtr = MOMO_NULL_UINTPTR;
		constexpr static uintptr_t invalidPtr = MOMO_INVALID_UINTPTR;
		static_assert(nullPtr != invalidPtr);

#ifdef MOMO_MEM_MANAGER_PTR_USEFUL_BIT_COUNT
		constexpr static size_t ptrUsefulBitCount = MOMO_MEM_MANAGER_PTR_USEFUL_BIT_COUNT;
		static_assert(ptrUsefulBitCount <= sizeof(void*) * 8);
#else
		constexpr static size_t ptrUsefulBitCount = sizeof(void*) * 8;
#endif

		constexpr static size_t maxAlignment = MOMO_MAX_ALIGNMENT;
		constexpr static size_t maxAllocAlignment = alignof(std::max_align_t);
		static_assert(std::has_single_bit(maxAllocAlignment));
		static_assert(maxAllocAlignment % maxAlignment == 0);

		constexpr static size_t maxFastFunctorSize = MOMO_MAX_FAST_FUNCTOR_SIZE;
		//static_assert(maxFastFunctorSize >= sizeof(void*));

		constexpr static size_t maxSize = SIZE_MAX;

		constexpr static uint32_t max32 = UINT32_MAX;
	};

	template<template<typename...> typename ClassTempl>	// vs
	class Swappable
	{
	public:
		template<typename... Params>
		friend void swap(ClassTempl<Params...>& object1, ClassTempl<Params...>& object2)
			noexcept(noexcept(object1.Swap(object2)))
			requires requires { { object1.Swap(object2) }; }
		{
			object1.Swap(object2);
		}

		template<typename... Params>
		friend void swap(ClassTempl<Params...>& object1, ClassTempl<Params...>& object2)	//?
			noexcept(noexcept(object1.swap(object2)))
			requires requires { { object1.swap(object2) }; }
		{
			object1.swap(object2);
		}
	};

	class Rangeable
	{
	public:
		template<std::derived_from<Rangeable> Class>
		friend auto size(const Class& object) noexcept(noexcept(object.GetCount()))
		{
			return object.GetCount();
		}

		template<std::derived_from<Rangeable> Class>
		friend auto begin(Class& object) noexcept(noexcept(object.GetBegin()))
		{
			return object.GetBegin();
		}

		template<std::derived_from<Rangeable> Class>
		friend auto end(Class& object) noexcept(noexcept(object.GetEnd()))
		{
			return object.GetEnd();
		}
	};

	class ContainerAssigner
	{
	public:
		template<typename Container>
		static Container& Move(Container&& srcCont, Container& dstCont) noexcept
		{
			if (&srcCont != &dstCont)
			{
				srcCont.Swap(dstCont);
				if (!srcCont.IsEmpty())
				{
					if constexpr (requires { srcCont.Clear(true); })
						srcCont.Clear(true);
					else
						srcCont.Clear();
				}
			}
			return dstCont;
		}

		template<typename Container>
		static Container& Copy(const Container& srcCont, Container& dstCont)
		{
			if (&srcCont != &dstCont)
				Container(srcCont).Swap(dstCont);
			return dstCont;
		}
	};

	class ContainerAssignerStd
	{
	public:
		template<typename Container,
			typename AllocatorTraits = std::allocator_traits<typename Container::allocator_type>>
		constexpr static bool isNothrowMoveAssignable = AllocatorTraits::is_always_equal::value
			|| AllocatorTraits::propagate_on_container_move_assignment::value;

	public:
		template<typename Container>
		static Container& Move(Container&& srcCont, Container& dstCont)
			noexcept(isNothrowMoveAssignable<Container>)
		{
			typedef typename Container::allocator_type Allocator;
			if (&srcCont != &dstCont)
			{
				Allocator alloc = dstCont.get_allocator();
				dstCont.get_nested_container() = (srcCont.get_allocator() == alloc ||
					std::allocator_traits<Allocator>::propagate_on_container_move_assignment::value)
						? std::move(srcCont.get_nested_container())
						: std::move(Container(std::move(srcCont), alloc).get_nested_container());
			}
			return dstCont;
		}

		template<typename Container>
		static Container& Copy(const Container& srcCont, Container& dstCont)
		{
			typedef typename Container::allocator_type Allocator;
			if (&srcCont != &dstCont)
			{
				Allocator alloc =
					std::allocator_traits<Allocator>::propagate_on_container_copy_assignment::value
						? srcCont.get_allocator() : dstCont.get_allocator();
				dstCont.get_nested_container() =
					std::move(Container(srcCont, alloc).get_nested_container());
			}
			return dstCont;
		}

		template<typename Container>
		static void Swap(Container& cont1, Container& cont2) noexcept
		{
			typedef typename Container::allocator_type Allocator;
			MOMO_ASSERT(std::allocator_traits<Allocator>::propagate_on_container_swap::value
				|| cont1.get_allocator() == cont2.get_allocator());
			cont1.get_nested_container().Swap(cont2.get_nested_container());
		}
	};
}

enum class CheckMode
{
	assertion = 1,
	exception = 2,
	bydefault = MOMO_DEFAULT_CHECK_MODE,
};

enum class ExtraCheckMode
{
	nothing = 0,
	assertion = 1,
	bydefault = MOMO_DEFAULT_EXTRA_CHECK_MODE,
};

} // namespace momo
