/**********************************************************\

  This file is part of the
  https://github.com/morzhovets/momo
  project, distributed under the MIT License. See
  https://github.com/morzhovets/momo/blob/master/LICENSE
  for details.

  momo/details/ListChunker.h

  namespace momo:
    class ListChunker

\**********************************************************/

#pragma once

#include "../MemManager.h"

namespace momo
{

template<size_t tMaxCount = 8>
class ListChunker
{
public:
	constexpr static size_t maxCount = tMaxCount;

	typedef std::byte* Chunk;
	typedef std::byte* Block;
	typedef size_t State;

	constexpr static Chunk nullChunk = nullptr;
	constexpr static Block nullBlock = nullptr;

private:
	constexpr static size_t chunkAlignment = internal::Const::maxAllocAlignment;
	static_assert(maxCount <= chunkAlignment);
	static_assert(maxCount <= sizeof(State) * 8);

public:
	template<typename Item, conceptMemManager MemManager>
	static Chunk NewChunk(MemManager& memManager, size_t itemCount)
	{
		MOMO_ASSERT(itemCount <= maxCount);
		std::byte* begin = internal::MemManagerProxy<MemManager>::template Allocate<std::byte>(
			memManager, pvGetChunkSize<Item>(itemCount));
		return pvNewChunk(begin);
	}

	template<typename Item, conceptMemManager MemManager>
	static void DeleteChunk(MemManager& memManager, Chunk chunk, size_t itemCount) noexcept
	{
		MOMO_ASSERT(itemCount <= maxCount);
		std::byte* begin = chunk - pvGetChunkHeadSize();
		internal::MemManagerProxy<MemManager>::Deallocate(memManager, begin,
			pvGetChunkSize<Item>(itemCount));
	}

	static Block NewBlock(Chunk chunk, size_t blockIndex) noexcept
	{
		MOMO_ASSERT(blockIndex < maxCount);
		State state = GetState(chunk);
		//MOMO_ASSERT
		state += State{1} << blockIndex;
		pvSetState(chunk, state);
		return GetBlock(chunk, blockIndex);
	}

	static void DeleteBlock(Block block) noexcept
	{
		Chunk chunk = GetChunk(block);
		size_t blockIndex = GetBlockIndex(block);
		State state = GetState(chunk);
		//MOMO_ASSERT
		state -= State{1} << blockIndex;
		pvSetState(chunk, state);
	}

	//template<typename Item>
	//static Item* GetItemPtr(Block block) noexcept
	//{
	//	return GetItemPtr<Item>(GetChunk(block), GetBlockIndex(block));
	//}

	template<typename Item>
	static Item* GetItemPtr(Chunk chunk, size_t blockIndex) noexcept
	{
		MOMO_ASSERT(blockIndex < maxCount);
		return internal::PtrCaster::FromBytePtr<Item>(chunk + blockIndex * sizeof(Item));
	}

	static Chunk GetChunk(Block block) noexcept
	{
		return block - GetBlockIndex(block);
	}

	static size_t GetBlockIndex(Block block) noexcept
	{
		return static_cast<size_t>(internal::PtrCaster::ToUInt(block)) % chunkAlignment;
	}

	static Block GetBlock(Chunk chunk, size_t blockIndex) noexcept
	{
		MOMO_ASSERT(blockIndex < maxCount);
		return chunk + blockIndex;
	}

	static State GetState(Chunk chunk) noexcept
	{
		return internal::MemCopyer::FromBuffer<State>(pvGetStatePosition(chunk));
	}

	static Chunk GetPrevChunk(Chunk chunk) noexcept
	{
		return internal::MemCopyer::FromBuffer<Chunk>(pvGetPrevChunkPosition(chunk));
	}

	static void SetPrevChunk(Chunk chunk, Chunk prevChunk) noexcept
	{
		return internal::MemCopyer::ToBuffer(prevChunk, pvGetPrevChunkPosition(chunk));
	}

	static Chunk GetNextChunk(Chunk chunk) noexcept
	{
		return internal::MemCopyer::FromBuffer<Chunk>(pvGetNextChunkPosition(chunk));
	}

	static void SetNextChunk(Chunk chunk, Chunk nextChunk) noexcept
	{
		return internal::MemCopyer::ToBuffer(nextChunk, pvGetNextChunkPosition(chunk));
	}

private:
	static constexpr size_t pvGetChunkHeadSize() noexcept
	{
		return internal::UIntMath<>::Ceil(sizeof(State) + 2 * sizeof(Chunk), chunkAlignment);
	}

	template<typename Item>
	static size_t pvGetChunkSize(size_t itemCount) noexcept
	{
		return pvGetChunkHeadSize() + itemCount * sizeof(Item);
	}

	static Chunk pvNewChunk(std::byte* begin) noexcept
	{
		Chunk chunk = begin + pvGetChunkHeadSize();
		MOMO_ASSERT(static_cast<size_t>(internal::PtrCaster::ToUInt(chunk)) % chunkAlignment == 0);
		pvSetState(chunk, State{0});
		SetPrevChunk(chunk, nullChunk);
		SetNextChunk(chunk, nullChunk);
		return chunk;
	}

	static void pvSetState(Chunk chunk, State state) noexcept
	{
		return internal::MemCopyer::ToBuffer(state, pvGetStatePosition(chunk));
	}

	static std::byte* pvGetStatePosition(Chunk chunk) noexcept
	{
		return chunk - sizeof(State);
	}

	static std::byte* pvGetPrevChunkPosition(Chunk chunk) noexcept
	{
		return pvGetStatePosition(chunk) - 2 * sizeof(Chunk);
	}

	static std::byte* pvGetNextChunkPosition(Chunk chunk) noexcept
	{
		return pvGetStatePosition(chunk) - sizeof(Chunk);
	}
};

} // namespace momo
