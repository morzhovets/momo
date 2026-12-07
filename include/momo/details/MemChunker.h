/**********************************************************\

  This file is part of the
  https://github.com/morzhovets/momo
  project, distributed under the MIT License. See
  https://github.com/morzhovets/momo/blob/master/LICENSE
  for details.

  momo/details/MemChunker.h
  
  namespace momo:
    concept conceptMemChunkerParams
    class MemChunker

\**********************************************************/

#pragma once

#include "../FunctionUtility.h"
#include "../MemManager.h"

namespace momo
{

template<typename MemChunkerParams>
concept conceptMemChunkerParams =
	std::is_nothrow_destructible_v<MemChunkerParams> &&
	std::is_nothrow_move_constructible_v<MemChunkerParams> &&
	std::is_nothrow_move_assignable_v<MemChunkerParams> &&
	requires (const MemChunkerParams& params)
	{
		{ params.GetBlockSize() } -> std::same_as<size_t>;
		{ params.GetBlockAlignment() } -> std::same_as<size_t>;
		{ params.GetBlockCount() } -> std::same_as<size_t>;
	};

template<conceptMemChunkerParams TParams>
class MemChunker : public TParams
{
public:
	typedef TParams Params;

	typedef std::byte* Chunk;
	typedef std::byte* Block;
	//typedef void* Block;

	constexpr static Chunk nullChunk = nullptr;

private:
	struct ChunkBytes
	{
		int8_t firstFreeBlockIndex;
		int8_t freeBlockCount;
	};

public:
	explicit MemChunker(Params&& params)
		: Params(std::move(params))
	{
	}

	template<conceptMemManager MemManager>
	Chunk NewChunk(MemManager& memManager) const
	{
		std::byte* begin = internal::MemManagerProxy<MemManager>::template Allocate<std::byte>(
			memManager, pvGetChunkSize());
		return pvNewChunk(begin);
	}

	template<conceptMemManager MemManager>
	void DeleteChunk(MemManager& memManager, Chunk chunk) const noexcept
	{
		std::byte* begin = pvGetBlock(chunk, pvGetFirstBlockIndex(chunk))
			- size_t{pvGetBeginOffset(chunk)};
		internal::MemManagerProxy<MemManager>::Deallocate(memManager, begin, pvGetChunkSize());
	}

	Block NewBlock(Chunk chunk, size_t& freeBlockCount) const noexcept
	{
		std::byte* bytesPos = pvGetChunkBytesPosition(chunk);
		ChunkBytes bytes = pvGetChunkBytes(bytesPos);
		MOMO_ASSERT(bytes.freeBlockCount > 0);
		Block block = pvGetBlock(chunk, bytes.firstFreeBlockIndex);
		bytes.firstFreeBlockIndex = pvGetNextFreeBlockIndex(block);
		--bytes.freeBlockCount;
		pvSetChunkBytes(bytesPos, bytes);
		freeBlockCount = static_cast<size_t>(bytes.freeBlockCount);
		return block;
	}

	void DeleteBlock(Block block, Chunk& chunk, size_t& freeBlockCount) const noexcept
	{
		int8_t blockIndex = pvGetBlockIndex(block, chunk);
		freeBlockCount = static_cast<size_t>(pvDeleteBlock(block, chunk, blockIndex));
	}

	template<internal::conceptPredicate<Block> BlockFilter>
	void DeleteBlocks(Chunk chunk, FastCopyableFunctor<BlockFilter> blockFilter) const
	{
		int8_t firstBlockIndex = pvGetFirstBlockIndex(chunk);
		internal::BitMath::Word freeBlockBits[internal::BitMath::GetWordCount(127)] = {};
		ChunkBytes bytes = pvGetChunkBytes(pvGetChunkBytesPosition(chunk));
		int8_t freeBlockIndex = bytes.firstFreeBlockIndex;
		for (int8_t i = 0; i < bytes.freeBlockCount; ++i)
		{
			internal::BitMath::SetBit(freeBlockBits, static_cast<size_t>(freeBlockIndex - firstBlockIndex));
			freeBlockIndex = pvGetNextFreeBlockIndex(pvGetBlock(chunk, freeBlockIndex));
		}
		for (size_t i = 0; i < Params::GetBlockCount(); ++i)
		{
			if (internal::BitMath::GetBit(freeBlockBits, i))
				continue;
			int8_t blockIndex = firstBlockIndex + static_cast<int8_t>(i);
			Block block = pvGetBlock(chunk, blockIndex);
			if (blockFilter(block))
				pvDeleteBlock(block, chunk, blockIndex);
		}
	}

	static void* GetPtr(Block block) noexcept
	{
		return block;
	}

	Chunk GetPrevChunk(Chunk chunk) const noexcept
	{
		return internal::MemCopyer::FromBuffer<Chunk>(pvGetPrevChunkPosition(chunk));
	}

	void SetPrevChunk(Chunk chunk, Chunk prevChunk) const noexcept
	{
		return internal::MemCopyer::ToBuffer(prevChunk, pvGetPrevChunkPosition(chunk));
	}

	Chunk GetNextChunk(Chunk chunk) const noexcept
	{
		return internal::MemCopyer::FromBuffer<Chunk>(pvGetNextChunkPosition(chunk));
	}

	void SetNextChunk(Chunk chunk, Chunk nextChunk) const noexcept
	{
		return internal::MemCopyer::ToBuffer(nextChunk, pvGetNextChunkPosition(chunk));
	}

private:
	size_t pvGetAlignmentAddend() const noexcept
	{
		const size_t blockAlignment = Params::GetBlockAlignment();
		return blockAlignment - internal::UIntMath<>::Min(internal::Const::maxAllocAlignment,
			size_t{1} << std::countr_zero(blockAlignment));
	}

	static int8_t pvGetNextFreeBlockIndex(Block block) noexcept
	{
		return internal::MemCopyer::FromBuffer<int8_t>(block);
	}

	static void pvSetNextFreeBlockIndex(Block block, int8_t nextFreeBlockIndex) noexcept
	{
		internal::MemCopyer::ToBuffer(nextFreeBlockIndex, block);
	}

	Block pvGetBlock(Chunk chunk, int8_t index) const noexcept
	{
		return chunk + ptrdiff_t{index} * static_cast<ptrdiff_t>(Params::GetBlockSize())
			+ (static_cast<ptrdiff_t>(Params::GetBlockAlignment()) & -ptrdiff_t{index >= 0});
	}

	int8_t pvGetBlockIndex(Block block, Chunk& chunk) const noexcept
	{
		const uintptr_t uipBlockSize = uintptr_t{Params::GetBlockSize()};
		const uintptr_t uipBlockAlignment = uintptr_t{Params::GetBlockAlignment()};
		const uintptr_t uipBlockCount = uintptr_t{Params::GetBlockCount()};
		uintptr_t uipBlock = internal::PtrCaster::ToUInt(block);
		MOMO_ASSERT(uipBlock % uipBlockAlignment == 0);
		ptrdiff_t dir = static_cast<ptrdiff_t>(((uipBlock % uipBlockSize) / uipBlockAlignment) % 2);
		ptrdiff_t index = static_cast<ptrdiff_t>((uipBlock / uipBlockSize) % uipBlockCount)
			- (static_cast<ptrdiff_t>(uipBlockCount) & (dir - 1));
		chunk = block - index * static_cast<ptrdiff_t>(uipBlockSize)
			- (static_cast<ptrdiff_t>(uipBlockAlignment) & -dir);
		return static_cast<int8_t>(index);
	}

	Chunk pvNewChunk(std::byte* begin) const noexcept
	{
		const uintptr_t uipBlockSize = uintptr_t{Params::GetBlockSize()};
		const uintptr_t uipBlockAlignment = uintptr_t{Params::GetBlockAlignment()};
		const uintptr_t uipBlockCount = uintptr_t{Params::GetBlockCount()};
		uintptr_t uipBegin = internal::PtrCaster::ToUInt(begin);
		uintptr_t uipBlock = internal::UIntMath<uintptr_t>::Ceil(uipBegin, uipBlockAlignment);
		uipBlock += (uipBlock % uipBlockSize) % (2 * uipBlockAlignment);
		if ((uipBlock + uipBlockAlignment) % uipBlockSize == 0)
			uipBlock += uipBlockAlignment;
		if ((uipBlock / uipBlockSize) % uipBlockCount == 0)
			uipBlock += uipBlockAlignment;
		size_t beginOffset = static_cast<size_t>(uipBlock - uipBegin);
		MOMO_ASSERT(beginOffset < (1 << 16));
		Block block = begin + beginOffset;
		Chunk chunk;
		int8_t blockIndex = pvGetBlockIndex(block, chunk);
		pvSetFirstBlockIndex(chunk, blockIndex);
		ChunkBytes bytes;
		bytes.firstFreeBlockIndex = blockIndex;
		bytes.freeBlockCount = static_cast<int8_t>(uipBlockCount);
		pvSetChunkBytes(pvGetChunkBytesPosition(chunk), bytes);
		SetPrevChunk(chunk, nullChunk);
		SetNextChunk(chunk, nullChunk);
		pvSetBeginOffset(chunk, static_cast<uint16_t>(beginOffset));
		for (uintptr_t i = 1; i < uipBlockCount; ++i)
		{
			++blockIndex;
			pvSetNextFreeBlockIndex(block, blockIndex);
			block = pvGetBlock(chunk, blockIndex);
		}
		pvSetNextFreeBlockIndex(block, int8_t{-128});
		return chunk;
	}

	int8_t pvDeleteBlock(Block block, Chunk chunk, int8_t blockIndex) const noexcept
	{
		std::byte* bytesPos = pvGetChunkBytesPosition(chunk);
		ChunkBytes bytes = pvGetChunkBytes(bytesPos);
		pvSetNextFreeBlockIndex(block, bytes.firstFreeBlockIndex);
		bytes.firstFreeBlockIndex = blockIndex;
		++bytes.freeBlockCount;
		pvSetChunkBytes(bytesPos, bytes);
		return bytes.freeBlockCount;
	}

	size_t pvGetChunkSize() const noexcept
	{
		const size_t blockSize = Params::GetBlockSize();
		const size_t blockAlignment = Params::GetBlockAlignment();
		return Params::GetBlockCount() * blockSize + pvGetAlignmentAddend()
			+ (2 + (blockSize / blockAlignment) % 2) * blockAlignment
			+ (pvIsChunkBytesNear() ? 0 : sizeof(ChunkBytes))
			+ 2 * sizeof(Chunk) + sizeof(uint16_t);
	}

	static int8_t pvGetFirstBlockIndex(Chunk chunk) noexcept
	{
		return internal::MemCopyer::FromBuffer<int8_t>(chunk);
	}

	static void pvSetFirstBlockIndex(Chunk chunk, int8_t firstBlockIndex) noexcept
	{
		internal::MemCopyer::ToBuffer(firstBlockIndex, chunk);
	}

	ChunkBytes pvGetChunkBytes(std::byte* chunkBytesPos) const noexcept
	{
		return internal::MemCopyer::FromBuffer<ChunkBytes>(chunkBytesPos);
	}

	void pvSetChunkBytes(std::byte* chunkBytesPos, ChunkBytes chunkBytes) const noexcept
	{
		internal::MemCopyer::ToBuffer(chunkBytes, chunkBytesPos);
	}

	std::byte* pvGetChunkBytesPosition(Chunk chunk) const noexcept
	{
		return pvIsChunkBytesNear() ? chunk + 1 : pvGetBlocksEndPosition(chunk);
	}

	std::byte* pvGetPrevChunkPosition(Chunk chunk) const noexcept
	{
		return pvGetBlocksEndPosition(chunk) + (pvIsChunkBytesNear() ? 0 : sizeof(ChunkBytes));
	}

	std::byte* pvGetNextChunkPosition(Chunk chunk) const noexcept
	{
		return pvGetPrevChunkPosition(chunk) + sizeof(Chunk);
	}

	uint16_t pvGetBeginOffset(Chunk chunk) const noexcept
	{
		return internal::MemCopyer::FromBuffer<uint16_t>(pvGetBeginOffsetPosition(chunk));
	}

	void pvSetBeginOffset(Chunk chunk, uint16_t beginOffset) const noexcept
	{
		internal::MemCopyer::ToBuffer(beginOffset, pvGetBeginOffsetPosition(chunk));
	}

	std::byte* pvGetBeginOffsetPosition(Chunk chunk) const noexcept
	{
		return pvGetNextChunkPosition(chunk) + sizeof(Chunk);
	}

	std::byte* pvGetBlocksEndPosition(Chunk chunk) const noexcept
	{
		return chunk + Params::GetBlockAlignment()
			+ (Params::GetBlockCount() - static_cast<size_t>(-pvGetFirstBlockIndex(chunk)))
				* Params::GetBlockSize();
	}

	bool pvIsChunkBytesNear() const noexcept
	{
		return Params::GetBlockAlignment() >= sizeof(ChunkBytes) + 1;
	}
};

} // namespace momo
