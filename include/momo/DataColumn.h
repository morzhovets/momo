/**********************************************************\

  This file is part of the
  https://github.com/morzhovets/momo
  project, distributed under the MIT License. See
  https://github.com/morzhovets/momo/blob/branch_cpp11/LICENSE
  for details.

  momo/DataColumn.h

  macros:
    MOMO_DATA_COLUMN_STRUCT
    MOMO_DATA_COLUMN_STRING_TAG
    MOMO_DATA_COLUMN_STRING

  namespace momo:
    class DataEquality
    class DataAssignment
    struct DataStructDefault
    class DataColumn
    class DataColumnInfo
    class DataColumnInfoNative
    class DataSettings
    class DataColumnTraits
    class DataItemTraits
    class DataColumnList
    class DataColumnListStatic
    class DataColumnListNative

\**********************************************************/

#ifndef MOMO_INCLUDE_GUARD_DATA_COLUMN
#define MOMO_INCLUDE_GUARD_DATA_COLUMN

#include "Array.h"
#include "HashSet.h"

#ifndef MOMO_DISABLE_TYPE_INFO
# include <typeinfo>
#endif

#define MOMO_DATA_COLUMN_STRUCT(Struct, name) \
	constexpr momo::DataColumn<decltype(std::declval<Struct>().name), Struct> \
		name{offsetof(Struct, name), #Struct "." #name}

#define MOMO_DATA_COLUMN_STRING_TAG(Tag, Type, name) \
	constexpr momo::DataColumn<Type, Tag> name{#name}

#define MOMO_DATA_COLUMN_STRING(Type, name) \
	MOMO_DATA_COLUMN_STRING_TAG(momo::DataStructDefault<>, Type, name)

namespace momo
{

namespace internal
{
	class StrHasher
	{
	private:
		constexpr static uint64_t fnvBasis64 = 14695981039346656037ull;
		constexpr static uint64_t fnvPrime64 = 1099511628211ull;
		constexpr static uint64_t mask32 = (uint64_t{1} << 32) - 1;

	public:
		// Fowler-Noll-Vo hash function (1a)
		static constexpr uint64_t GetHashCode64(const char* str) noexcept
		{
#if MOMO_CONSTEXPR_VERSION < 201304L	// c++11
			return pvGetHashCode(str, fnvBasis64);
#else
			uint64_t hashCode = fnvBasis64;
			for (const char* p = str; *p != '\0'; ++p)
				hashCode = pvAccumulate(hashCode, *p);
			return hashCode;
#endif
		}

	private:
		static constexpr uint64_t pvGetHashCode(const char* str, uint64_t hashCode) noexcept
		{
			return (*str == '\0') ? hashCode : pvGetHashCode(str + 1, pvAccumulate(hashCode, *str));
		}

		static constexpr uint64_t pvAccumulate(uint64_t hashCode, char c) noexcept
		{
			return pvMult(hashCode ^ uint64_t{static_cast<unsigned char>(c)}, fnvPrime64);
		}

		static constexpr uint64_t pvMult(uint64_t value1, uint64_t value2) noexcept
		{
			// Avoid C4307 (integral constant overflow) for _MSC_VER < 1939
			return (((value1 & mask32) * (value2 & mask32)) & mask32)
				+ (((value1 & mask32) * (value2 >> 32)
					+ (value1 >> 32) * (value2 & mask32)
					+ (((value1 & mask32) * (value2 & mask32)) >> 32)) << 32);
		}
	};

	template<typename Item>
	struct DataMutable
	{
	};

	template<typename Struct>
	struct IsStructWithMembers
		: public BoolConstant<std::is_class<Struct>::value && !std::is_empty<Struct>::value>
	{
	};

	template<typename TColumn>
	struct DataColumnItemSelector
	{
		typedef typename TColumn::Item Item;
	};

	template<typename TItem, typename TStruct>
	struct DataColumnItemSelector<TItem TStruct::*>
	{
		typedef TItem Item;	//?
	};

	template<typename TStruct>
	class DataColumnInfoBase
	{
	public:
		typedef TStruct Struct;

	private:
		template<typename Struct,
			typename = void>
		struct VisitableItemsSelector
		{
			typedef std::tuple<> VisitableItems;
		};

#ifndef MOMO_DISABLE_TYPE_INFO
		template<typename Struct>
		struct VisitableItemsSelector<Struct, Void<typename Struct::VisitableItems>>
		{
			typedef typename Struct::VisitableItems VisitableItems;
		};
#endif

	public:
		typedef typename VisitableItemsSelector<Struct>::VisitableItems VisitableItems;

	public:
#ifndef MOMO_DISABLE_TYPE_INFO
		const std::type_info& GetTypeInfo() const noexcept
		{
			return mTypeInfo;
		}
#endif

	protected:
		template<typename Item>
		explicit DataColumnInfoBase(Item*) noexcept
#ifndef MOMO_DISABLE_TYPE_INFO
			: mTypeInfo(typeid(Item))
#endif
		{
		}

		template<typename ColumnInfo, typename QVoid, typename PtrVisitor>
		void ptVisit(QVoid* item, const PtrVisitor& ptrVisitor) const
		{
#ifndef MOMO_DISABLE_TYPE_INFO
			pvVisitRec<ColumnInfo, 0>(item, ptrVisitor);
#else
			pvVisit<ColumnInfo>(item, ptrVisitor);
#endif
		}

	private:
#ifndef MOMO_DISABLE_TYPE_INFO
		template<typename ColumnInfo, size_t index, typename QVoid, typename PtrVisitor>
		EnableIf<(index < std::tuple_size<VisitableItems>::value)>
		pvVisitRec(QVoid* item, const PtrVisitor& ptrVisitor) const
		{
			typedef typename std::tuple_element<index, VisitableItems>::type Item;
			if (typeid(Item) == mTypeInfo)
				pvVisit<ColumnInfo>(PtrCaster::FromBytePtr<Item, true, true>(item), ptrVisitor);
			else
				pvVisitRec<ColumnInfo, index + 1>(item, ptrVisitor);
		}

		template<typename ColumnInfo, size_t index, typename QVoid, typename PtrVisitor>
		EnableIf<(index == std::tuple_size<VisitableItems>::value)>
		pvVisitRec(QVoid* item, const PtrVisitor& ptrVisitor) const
		{
			pvVisit<ColumnInfo>(item, ptrVisitor);
		}
#endif

		template<typename ColumnInfo, typename QItem, typename PtrVisitor>
		EnableIf<IsInvocable<const PtrVisitor&, void, QItem*, const ColumnInfo&>::value>
		pvVisit(QItem* item, const PtrVisitor& ptrVisitor) const
		{
			ptrVisitor(item, *static_cast<const ColumnInfo*>(this));
		}

		template<typename ColumnInfo, typename QItem, typename PtrVisitor>
		EnableIf<IsInvocable<const PtrVisitor&, void, QItem*>::value &&
			!IsInvocable<const PtrVisitor&, void, QItem*, const ColumnInfo&>::value>
		pvVisit(QItem* item, const PtrVisitor& ptrVisitor) const
		{
			ptrVisitor(item);
		}

	private:
#ifndef MOMO_DISABLE_TYPE_INFO
		const std::type_info& mTypeInfo;
#endif
	};
}

template<typename... Columns>
class DataEquality
{
private:
	typedef std::tuple<DataEquality<Columns>...> Tuple;

public:
	DataEquality(std::pair<const Columns&,
		const typename internal::DataColumnItemSelector<Columns>::Item&>... pairs) noexcept
		: mTuple(pairs...)
	{
	}

#ifndef MOMO_HAS_GUARANTEED_COPY_ELISION
	DataEquality(DataEquality&&) noexcept = default;
#endif

	DataEquality(const DataEquality&) = delete;

	~DataEquality() noexcept = default;

	DataEquality& operator=(const DataEquality&) = delete;

	template<size_t index>
	const typename std::tuple_element<index, Tuple>::type& Get() const noexcept
	{
		return std::get<index>(mTuple);
	}

	template<typename RightColumn>
	DataEquality<Columns..., RightColumn> And(const RightColumn& rightColumn,
		const typename internal::DataColumnItemSelector<RightColumn>::Item& rightItem) && noexcept
	{
		return pvAnd(rightColumn, rightItem,
			typename internal::SequenceMaker<sizeof...(Columns)>::Sequence());
	}

private:
	template<typename RightColumn, size_t... sequence>
	DataEquality<Columns..., RightColumn> pvAnd(const RightColumn& rightColumn,
		const typename internal::DataColumnItemSelector<RightColumn>::Item& rightItem,
		internal::Sequence<sequence...>) const noexcept
	{
		return DataEquality<Columns..., RightColumn>(
			std::pair<const Columns&, const typename internal::DataColumnItemSelector<Columns>::Item&>(
				Get<sequence>().GetColumn(), Get<sequence>().GetItem())...,
			std::pair<const RightColumn&, const typename internal::DataColumnItemSelector<RightColumn>::Item&>(
				rightColumn, rightItem));
	}

private:
	Tuple mTuple;
};

template<typename Column>
class DataEquality<Column>
{
public:
	typedef typename internal::DataColumnItemSelector<Column>::Item Item;

public:
	DataEquality(const Column& column, const Item& item) noexcept
		: mColumn(column),
		mItem(item)
	{
	}

	DataEquality(std::pair<const Column&, const Item&> pair) noexcept
		: DataEquality(pair.first, pair.second)
	{
	}

#ifndef MOMO_HAS_GUARANTEED_COPY_ELISION
	DataEquality(DataEquality&&) noexcept = default;
#endif

	DataEquality(const DataEquality&) = delete;

	~DataEquality() noexcept = default;

	DataEquality& operator=(const DataEquality&) = delete;

	const Column& GetColumn() const noexcept
	{
		return mColumn;
	}

	const Item& GetItem() const noexcept
	{
		return mItem;
	}

	template<size_t index>
	const DataEquality& Get() const noexcept
	{
		MOMO_STATIC_ASSERT(index == 0);
		return *this;
	}

	template<typename RightColumn>
	DataEquality<Column, RightColumn> And(const RightColumn& rightColumn,
		const typename internal::DataColumnItemSelector<RightColumn>::Item& rightItem) && noexcept
	{
		typedef typename internal::DataColumnItemSelector<RightColumn>::Item RightItem;
		return DataEquality<Column, RightColumn>(
			std::pair<const Column&, const Item&>(mColumn, mItem),
			std::pair<const RightColumn&, const RightItem&>(rightColumn, rightItem));
	}

	template<typename... LeftColumns>
	friend DataEquality<LeftColumns..., Column> operator&&(
		DataEquality<LeftColumns...> leftEquals, DataEquality<Column> equal) noexcept
	{
		return std::move(leftEquals).And(equal.GetColumn(), equal.GetItem());
	}

private:
	const Column& mColumn;
	const Item& mItem;
};

#ifdef MOMO_HAS_DEDUCTION_GUIDES
template<typename Column>
DataEquality(Column, typename internal::DataColumnItemSelector<Column>::Item)
	-> DataEquality<Column>;
#endif

template<typename TColumn, typename TItemArg>
class DataAssignment
{
public:
	typedef TColumn Column;
	typedef TItemArg ItemArg;

public:
	DataAssignment(const Column& column, ItemArg&& itemArg) noexcept
		: mColumn(column),
		mItemArg(std::forward<ItemArg>(itemArg))
	{
	}

#ifndef MOMO_HAS_GUARANTEED_COPY_ELISION
	DataAssignment(DataAssignment&&) noexcept = default;
#endif

	DataAssignment(const DataAssignment&) = delete;

	~DataAssignment() noexcept = default;

	DataAssignment& operator=(const DataAssignment&) = delete;

	const Column& GetColumn() const noexcept
	{
		return mColumn;
	}

	ItemArg&& GetItemArg() const noexcept
	{
		return std::forward<ItemArg>(mItemArg);
	}

private:
	const Column& mColumn;
	ItemArg&& mItemArg;
};

#ifdef MOMO_HAS_DEDUCTION_GUIDES
template<typename Column, typename ItemArg>
DataAssignment(Column, ItemArg&)
	-> DataAssignment<Column, ItemArg&>;
#endif

template<typename... TVisitableItems>
struct DataStructDefault
{
	typedef std::tuple<TVisitableItems...> VisitableItems;
};

template<typename TItem,
	typename TStruct = DataStructDefault<>,
	typename TCode = uint64_t>
class DataColumn : public DataColumn<internal::DataMutable<TItem>, TStruct, TCode>
{
public:
	typedef TItem Item;
	typedef TStruct Struct;
	typedef TCode Code;

	typedef DataColumn BaseColumn;
	typedef DataColumn<internal::DataMutable<Item>, Struct, Code> MutableColumn;

private:
	constexpr static bool hasOffset = internal::IsStructWithMembers<Struct>::value;

public:
	template<bool hasOffset = DataColumn::hasOffset,
		internal::EnableIf<!hasOffset, void*> = nullptr>
	constexpr explicit DataColumn(Code code, const char* name = "") noexcept
		: mCode(code),
		mOffset(0),
		mName(name)
	{
	}

	template<bool hasOffset = DataColumn::hasOffset,
		internal::EnableIf<!hasOffset && std::is_same<Code, uint64_t>::value, void*> = nullptr>
	constexpr explicit DataColumn(const char* name) noexcept
		: DataColumn(internal::StrHasher::GetHashCode64(name), name)
	{
	}

	template<bool hasOffset = DataColumn::hasOffset,
		internal::EnableIf<hasOffset, void*> = nullptr>
	constexpr explicit DataColumn(Code code, size_t offset, const char* name = "") noexcept
		: mCode(code),
		mOffset(offset),
		mName(name)
	{
	}

	template<bool hasOffset = DataColumn::hasOffset,
		internal::EnableIf<hasOffset && std::is_same<Code, uint64_t>::value, void*> = nullptr>
	constexpr explicit DataColumn(size_t offset, const char* name = "") noexcept
		: DataColumn(static_cast<uint64_t>(offset), offset, name)	//?
	{
	}

	//DataColumn(const DataColumn&) = delete;

	//~DataColumn() noexcept = default;

	//DataColumn& operator=(const DataColumn&) = delete;

	const BaseColumn& GetBaseColumn() const noexcept
	{
		return *this;
	}

	constexpr Code GetCode() const noexcept
	{
		return mCode;
	}

	constexpr size_t GetOffset() const noexcept
	{
		MOMO_STATIC_ASSERT(hasOffset);
		return mOffset;
	}

	constexpr const char* GetName() const noexcept
	{
		return mName;
	}

	constexpr const MutableColumn& Mutable() const noexcept
	{
		return *this;
	}

	constexpr bool IsMutable() const noexcept
	{
		return false;
	}

	DataEquality<DataColumn> operator==(const Item& item) const noexcept
	{
		return DataEquality<DataColumn>(*this, item);
	}

	template<typename ItemArg>
	DataAssignment<DataColumn, ItemArg> operator=(ItemArg&& itemArg) const noexcept
	{
		return DataAssignment<DataColumn, ItemArg>(*this, std::forward<ItemArg>(itemArg));
	}

private:
	Code mCode;
	size_t mOffset;	// [[no_unique_address]]
	const char* mName;
};

template<typename TItem, typename TStruct, typename TCode>
class DataColumn<internal::DataMutable<TItem>, TStruct, TCode>
{
public:
	typedef TItem Item;
	typedef TStruct Struct;
	typedef TCode Code;

	typedef DataColumn<Item, Struct, Code> BaseColumn;

public:
	const BaseColumn& GetBaseColumn() const noexcept
	{
		return static_cast<const BaseColumn&>(*this);
	}

	constexpr bool IsMutable() const noexcept
	{
		return true;
	}

protected:
	constexpr explicit DataColumn() noexcept = default;

	DataColumn(const DataColumn&) noexcept = default;

	~DataColumn() noexcept = default;

	DataColumn& operator=(const DataColumn&) noexcept = default;
};

template<typename TStruct = DataStructDefault<>,	//?
	typename TCode = uint64_t>
class DataColumnInfo : public internal::DataColumnInfoBase<TStruct>
{
private:
	typedef internal::DataColumnInfoBase<TStruct> ColumnInfoBase;

public:
	using typename ColumnInfoBase::Struct;

	typedef TCode Code;

	template<typename Item>
	using Column = DataColumn<Item, Struct, Code>;

private:
	constexpr static bool hasOffset = internal::IsStructWithMembers<Struct>::value;

public:
	template<typename Item>
	DataColumnInfo(const Column<Item>& column) noexcept
		: ColumnInfoBase(static_cast<Item*>(nullptr)),
		mCode(GetCode(column)),
		mOffset(pvGetStaticOffset(column)),
		mName(column.GetName())
	{
	}

	template<typename Item>
	static Code GetCode(const Column<Item>& column) noexcept
	{
		return column.GetCode();
	}

	template<typename Item>
	static size_t GetStaticOffset(const Column<Item>& column) noexcept
	{
		MOMO_STATIC_ASSERT(hasOffset);
		return pvGetStaticOffset(column);
	}

	Code GetCode() const noexcept
	{
		return mCode;
	}

	size_t GetStaticOffset() const noexcept
	{
		MOMO_STATIC_ASSERT(hasOffset);
		return mOffset;
	}

	const char* GetName() const noexcept
	{
		return mName;
	}

	bool IsEqual(const DataColumnInfo& columnInfo) const noexcept
	{
		return mCode == columnInfo.mCode;
	}

	template<typename PtrVisitor>
	void Visit(const void* item, const PtrVisitor& ptrVisitor) const
	{
		ColumnInfoBase::template ptVisit<DataColumnInfo>(item, ptrVisitor);
	}

	template<typename PtrVisitor>
	void Visit(void* item, const PtrVisitor& ptrVisitor) const
	{
		ColumnInfoBase::template ptVisit<DataColumnInfo>(item, ptrVisitor);
	}

	template<typename Item>
	static DataEquality<Column<Item>> MakeEquality(
		const Column<Item>& column, const internal::Identity<Item>& item) noexcept
	{
		return DataEquality<Column<Item>>(column, item);
	}

	template<typename Item, typename ItemArg>
	static DataAssignment<Column<Item>, ItemArg> MakeAssignment(
		const Column<Item>& column, ItemArg&& itemArg) noexcept
	{
		return DataAssignment<Column<Item>, ItemArg>(column, std::forward<ItemArg>(itemArg));
	}

private:
	template<typename Item,
		bool hasOffset = DataColumnInfo::hasOffset>
	static internal::EnableIf<hasOffset,
	size_t> pvGetStaticOffset(const Column<Item>& column) noexcept
	{
		return column.GetOffset();
	}

	template<typename Item,
		bool hasOffset = DataColumnInfo::hasOffset>
	static internal::EnableIf<!hasOffset,
	size_t> pvGetStaticOffset(const Column<Item>& /*column*/) noexcept
	{
		return 0;
	}

private:
	Code mCode;
	size_t mOffset;	// [[no_unique_address]]
	const char* mName;
};

template<typename TStruct>
class DataColumnInfoNative : public internal::DataColumnInfoBase<TStruct>
{
private:
	typedef internal::DataColumnInfoBase<TStruct> ColumnInfoBase;

public:
	typedef TStruct Struct;
	//using typename ColumnInfoBase::Struct;	// vs2017

	template<typename Item>
	using Column = Item Struct::*;

public:
	template<typename Item>
	DataColumnInfoNative(const Column<Item>& column) noexcept
		: ColumnInfoBase(static_cast<Item*>(nullptr)),
		mOffset(GetStaticOffset(column))
	{
	}

	template<typename Item>
	static size_t GetStaticOffset(const Column<Item>& column) noexcept
	{
		static Struct staticStruct;	//?
		return static_cast<size_t>(
			internal::PtrCaster::ToBytePtr(std::addressof(staticStruct.*column))
			- internal::PtrCaster::ToBytePtr(std::addressof(staticStruct)));
	}

	size_t GetStaticOffset() const noexcept
	{
		return mOffset;
	}

	bool IsEqual(const DataColumnInfoNative& columnInfo) const noexcept
	{
		return mOffset == columnInfo.mOffset;
	}

	template<typename PtrVisitor>
	void Visit(const void* item, const PtrVisitor& ptrVisitor) const
	{
		ColumnInfoBase::template ptVisit<DataColumnInfoNative>(item, ptrVisitor);
	}

	template<typename PtrVisitor>
	void Visit(void* item, const PtrVisitor& ptrVisitor) const
	{
		ColumnInfoBase::template ptVisit<DataColumnInfoNative>(item, ptrVisitor);
	}

	template<typename Item>
	static DataEquality<Column<Item>> MakeEquality(
		const Column<Item>& column, const internal::Identity<Item>& item) noexcept
	{
		return DataEquality<Column<Item>>(column, item);
	}

	template<typename Item, typename ItemArg>
	static DataAssignment<Column<Item>, ItemArg> MakeAssignment(
		const Column<Item>& column, ItemArg&& itemArg) noexcept
	{
		return DataAssignment<Column<Item>, ItemArg>(column, std::forward<ItemArg>(itemArg));
	}

private:
	size_t mOffset;
};

template<bool tKeepRowNumber = false>
class DataSettings
{
public:
	constexpr static CheckMode checkMode = CheckMode::bydefault;
	constexpr static ExtraCheckMode extraCheckMode = ExtraCheckMode::bydefault;
	constexpr static bool checkVersion = MOMO_CHECK_ITERATOR_VERSION;
	constexpr static bool allowExceptionSuppression = true;

	constexpr static bool keepRowNumber = tKeepRowNumber;

	typedef ArraySettings<> TableRawsSettings;
	typedef ArraySettings<4, true, true> SelectionRawsSettings;
};

template<typename TStruct = DataStructDefault<>,
	size_t tLogVertexCount = 8>
class DataColumnTraits
{
public:
	typedef TStruct Struct;

	constexpr static size_t logVertexCount = tLogVertexCount;
	MOMO_STATIC_ASSERT(4 <= logVertexCount && logVertexCount <= 16);

	constexpr static size_t maxColumnCount = size_t{1} << (logVertexCount - 1);

	typedef DataColumnInfo<Struct> ColumnInfo;

	template<typename Item>
	using Column = typename ColumnInfo::template Column<Item>;

	template<typename Item>
	using QualifiedColumn = Column<Item>;

	typedef typename ColumnInfo::Code ColumnCode;

	class ColumnCodeHashTraits : public HashTraitsOpen<ColumnCode>
	{
	public:
		size_t GetHashCode(ColumnCode key) const noexcept
		{
			return static_cast<size_t>(key);
		}
	};

	typedef uint32_t Addend;

private:
	constexpr static size_t codeBitSize = (sizeof(ColumnCode) > 4) ? 64 : 32;

public:
	constexpr static size_t maxCodeParam = codeBitSize * (codeBitSize / 2 - logVertexCount + 1) - 1;

public:
	MOMO_FORCEINLINE static std::pair<size_t, size_t> GetVertices(
		ColumnCode columnCode, size_t codeParam) noexcept
	{
		typedef typename internal::UIntSelector<codeBitSize / 8>::UInt UIntCode;
		typedef internal::UIntMath<UIntCode> UIntCodeMath;
		constexpr size_t vertexCount = size_t{1} << logVertexCount;
		UIntCode code = static_cast<UIntCode>(columnCode);
		code = UIntCodeMath::RotateRight(code, codeParam % codeBitSize);
		size_t vertex1 = static_cast<size_t>(code) % vertexCount;
		code = UIntCodeMath::RotateRight(code, logVertexCount + codeParam / codeBitSize);
		size_t vertex2 = static_cast<size_t>(code) % vertexCount;
		vertex2 ^= size_t{vertex1 == vertex2};
		return { vertex1, vertex2 };
	}

	template<typename Item>
	static const typename QualifiedColumn<Item>::BaseColumn& GetBaseColumn(
		const QualifiedColumn<Item>& column) noexcept
	{
		return column.GetBaseColumn();
	}

	template<typename Item>
	static bool IsMutable(const QualifiedColumn<Item>& column) noexcept
	{
		return column.IsMutable();
	}
};

template<typename TMemManager>
class DataItemTraits
{
public:
	typedef TMemManager MemManager;

private:
	template<typename Item>
	using ItemManager = internal::ObjectManager<Item, MemManager>;

public:
	template<typename Item>
	static constexpr size_t GetSize() noexcept
	{
		return sizeof(Item);
	}

	template<typename Item>
	static constexpr size_t GetAlignment() noexcept
	{
		return ItemManager<Item>::alignment;
	}

	template<typename Item>
	static void Create(MemManager& memManager, Item* item)
	{
		(typename ItemManager<Item>::template Creator<>(memManager))(item);
	}

	template<typename Item>
	static void Destroy(MemManager* memManager, Item& item) noexcept
	{
		ItemManager<Item>::Destroyer::Destroy(memManager, item);
	}

	template<typename Item>
	static void Copy(MemManager& memManager, const Item& srcItem, Item* dstItem)
	{
		ItemManager<Item>::Copy(memManager, srcItem, dstItem);
	}

	template<typename ItemArg, typename Item>
	static void Assign(ItemArg&& itemArg, Item& item)
	{
		item = std::forward<ItemArg>(itemArg);
	}
};

template<typename TColumnTraits = DataColumnTraits<>,
	typename TMemManager = MemManagerDefault,
	typename TItemTraits = DataItemTraits<TMemManager>,
	typename TSettings = DataSettings<>>
class DataColumnList
{
public:
	typedef TColumnTraits ColumnTraits;
	typedef TMemManager MemManager;
	typedef TItemTraits ItemTraits;
	typedef TSettings Settings;

	typedef typename ColumnTraits::ColumnInfo ColumnInfo;

	template<typename Item>
	using Column = typename ColumnTraits::template Column<Item>;

	template<typename Item>
	using QualifiedColumn = typename ColumnTraits::template QualifiedColumn<Item>;

	typedef void Raw;

	class ColumnRecord : public ColumnInfo
	{
	public:
		explicit ColumnRecord(const ColumnInfo& columnInfo, size_t offset) noexcept	//?
			: ColumnInfo(columnInfo),
			mOffset(offset)
		{
		}

		size_t GetOffset() const noexcept
		{
			return mOffset;
		}

	private:
		size_t mOffset;
	};

private:
	constexpr static size_t logVertexCount = ColumnTraits::logVertexCount;
	constexpr static size_t maxColumnCount = ColumnTraits::maxColumnCount;
	constexpr static size_t maxCodeParam = ColumnTraits::maxCodeParam;

	constexpr static size_t vertexCount = size_t{1} << logVertexCount;
	MOMO_STATIC_ASSERT(maxColumnCount <= vertexCount);

	typedef typename ColumnTraits::Addend Addend;

	constexpr static Addend zeroAddend = 0;
	constexpr static Addend initAddend = Addend{1} << (sizeof(Addend) * 8 - 1);

	// http://cmph.sourceforge.net/papers/chm92.pdf
	class Graph
	{
	private:
		struct Edge
		{
			size_t vertex;
			size_t value;
			Edge* nextEdge;
		};

		constexpr static size_t maxEdgeCount = maxColumnCount * 2;

	public:
		explicit Graph() noexcept
			: mEdgeNumber(0)
		{
			std::fill(mEdges.begin(), mEdges.end(), nullptr);
		}

		Graph(const Graph&) = delete;

		~Graph() noexcept = default;

		Graph& operator=(const Graph&) = delete;

		void AddEdges(size_t vertex1, size_t vertex2, size_t value) noexcept
		{
			MOMO_EXTRA_CHECK(vertex1 != vertex2);
			pvAddEdge(vertex1, vertex2, value);
			pvAddEdge(vertex2, vertex1, value);
		}

		bool FillAddends(Addend* addends, size_t vertex) const noexcept
		{
			MOMO_ASSERT(addends[vertex] == zeroAddend);
			if (mEdges[vertex] == nullptr)
				return true;
			addends[vertex] = initAddend;
			return pvFillAddends(addends, vertex);
		}

		static size_t GetEdgeValue(Addend addend1, Addend addend2) noexcept
		{
			return size_t{static_cast<Addend>(addend1 + addend2)};
		}

	private:
		void pvAddEdge(size_t vertex1, size_t vertex2, size_t value) noexcept
		{
			MOMO_ASSERT(mEdgeNumber < vertexCount * 2);
			Edge* edge = &mEdgeStorage[mEdgeNumber];
			++mEdgeNumber;
			edge->vertex = vertex2;
			edge->value = value;
			edge->nextEdge = mEdges[vertex1];
			mEdges[vertex1] = edge;
		}

		bool pvFillAddends(Addend* addends, size_t vertex) const noexcept
		{
			Addend addend = addends[vertex];
			for (Edge* edge = mEdges[vertex]; edge != nullptr; edge = edge->nextEdge)
			{
				size_t vertex2 = edge->vertex;
				Addend& addend2 = addends[vertex2];
				if (addend2 == zeroAddend)
				{
					addend2 = static_cast<Addend>(edge->value) - addend;	//?
					if (addend2 == zeroAddend || GetEdgeValue(addend, addend2) != edge->value)
						return false;
					if (!pvFillAddends(addends, vertex2))
						return false;
				}
				else
				{
					if (GetEdgeValue(addend, addend2) != edge->value)
						return false;
				}
			}
			return true;
		}

	private:
		size_t mEdgeNumber;
		std::array<Edge, maxEdgeCount> mEdgeStorage;
		std::array<Edge*, vertexCount> mEdges;
	};

	typedef std::array<Addend, vertexCount> Addends;

	typedef typename ColumnTraits::ColumnCode ColumnCode;

	typedef typename ColumnTraits::ColumnCodeHashTraits ColumnCodeHashTraits;

	typedef HashSetCore<HashSetItemTraits<ColumnCode, MemManager>, ColumnCodeHashTraits,
		internal::NestedHashSetSettings<Settings::allowExceptionSuppression>> ColumnCodeSet;

	typedef internal::MemManagerPtr<MemManager> MemManagerPtr;

	typedef internal::NestedArrayIntCap<0, ColumnRecord, MemManagerPtr> Columns;

	typedef void (*RawItemsCreator)(MemManager&, const ColumnRecord*, const DataColumnList*,
		const Raw*, Raw*);
	typedef void (*RawItemsDestroyer)(MemManager*, const ColumnRecord*, Raw*) /*noexcept*/;

	struct FuncRecord
	{
		size_t columnIndex;
		RawItemsCreator rawItemsCreator;
		RawItemsDestroyer rawItemsDestroyer;
	};

	typedef internal::NestedArrayIntCap<0, FuncRecord, MemManagerPtr> FuncRecords;

	typedef internal::NestedArrayIntCap<0, internal::BitMath::Word, MemManagerPtr> MutableOffsets;

public:
	typedef typename Columns::ConstIterator ConstIterator;
	typedef ConstIterator Iterator;

public:
	DataColumnList()
		: DataColumnList(MemManager())
	{
	}

	explicit DataColumnList(MemManager memManager)
		: mCodeParam(0),
		mTotalSize(Settings::keepRowNumber ? sizeof(size_t) : 0),
		mAlignment(1),
		mColumnCodeSet(ColumnCodeHashTraits(), std::move(memManager)),
		mColumns(MemManagerPtr(GetMemManager())),
		mFuncRecords(MemManagerPtr(GetMemManager())),
		mMutableOffsets(MemManagerPtr(GetMemManager()))
	{
		std::fill(mAddends.begin(), mAddends.end(), Addend{zeroAddend});
	}

	template<typename Item, typename... Items>
	DataColumnList(const QualifiedColumn<Item>& column, const QualifiedColumn<Items>&... columns)
		: DataColumnList()
	{
		Add(column, columns...);
	}

	DataColumnList(DataColumnList&& columnList) noexcept
		: mCodeParam(columnList.mCodeParam),
		mAddends(columnList.mAddends),
		mTotalSize(columnList.mTotalSize),
		mAlignment(columnList.mAlignment),
		mColumnCodeSet(std::move(columnList.mColumnCodeSet)),
		mColumns(std::move(columnList.mColumns)),
		mFuncRecords(std::move(columnList.mFuncRecords)),
		mMutableOffsets(std::move(columnList.mMutableOffsets))
	{
	}

	DataColumnList(const DataColumnList& columnList)
		: mCodeParam(columnList.mCodeParam),
		mAddends(columnList.mAddends),
		mTotalSize(columnList.mTotalSize),
		mAlignment(columnList.mAlignment),
		mColumnCodeSet(columnList.mColumnCodeSet),
		mColumns(columnList.mColumns, MemManagerPtr(GetMemManager())),
		mFuncRecords(columnList.mFuncRecords, MemManagerPtr(GetMemManager())),
		mMutableOffsets(columnList.mMutableOffsets, MemManagerPtr(GetMemManager()))
	{
	}

	~DataColumnList() noexcept = default;

	DataColumnList& operator=(const DataColumnList&) = delete;

	ConstIterator GetBegin() const noexcept
	{
		return mColumns.GetBegin();
	}

	ConstIterator GetEnd() const noexcept
	{
		return mColumns.GetEnd();
	}

	MOMO_FRIENDS_SIZE_BEGIN_END_CONST(DataColumnList, ConstIterator)

	const MemManager& GetMemManager() const noexcept
	{
		return mColumnCodeSet.GetMemManager();
	}

	MemManager& GetMemManager() noexcept
	{
		return mColumnCodeSet.GetMemManager();
	}

	size_t GetCount() const noexcept
	{
		return mColumns.GetCount();
	}

	template<typename Item, typename... Items>
	void Add(const QualifiedColumn<Item>& column, const QualifiedColumn<Items>&... columns)
	{
		constexpr size_t columnCount = 1 + sizeof...(columns);
		std::array<bool, columnCount> columnMutables = {{ ColumnTraits::IsMutable(column),
			ColumnTraits::IsMutable(columns)... }};
		pvAdd(columnMutables.data(), GetBaseColumn(column), GetBaseColumn(columns)...);
	}

	template<typename Item>
	static auto GetBaseColumn(const QualifiedColumn<Item>& column) noexcept
		-> decltype(ColumnTraits::GetBaseColumn(column))
	{
		return ColumnTraits::GetBaseColumn(column);
	}

	bool IsMutable(size_t offset) const noexcept
	{
		MOMO_ASSERT(offset < mTotalSize);
		return internal::BitMath::GetBit(mMutableOffsets.GetItems(), offset);
	}

	size_t GetTotalSize() const noexcept
	{
		return mTotalSize;
	}

	size_t GetAlignment() const noexcept
	{
		return mAlignment;
	}

	void CreateRaw(MemManager& memManager, Raw* raw) const
	{
		pvCreateRaw(memManager, nullptr, nullptr, raw);
	}

	void DestroyRaw(MemManager* memManager, Raw* raw) const noexcept
	{
		for (const FuncRecord& funcRec : mFuncRecords)
			funcRec.rawItemsDestroyer(memManager, &mColumns[funcRec.columnIndex], raw);
	}

	void ImportRaw(MemManager& memManager, const DataColumnList& srcColumnList,
		const Raw* srcRaw, Raw* raw) const
	{
		pvCreateRaw(memManager, (&srcColumnList != this) ? &srcColumnList : nullptr, srcRaw, raw);
	}

	template<bool extraCheck = true,
		typename Item>
	MOMO_FORCEINLINE size_t GetOffset(const Column<Item>& column) const
	{
		ColumnCode columnCode = ColumnInfo::GetCode(column);
		MOMO_EXTRA_CHECK(!extraCheck || mColumnCodeSet.ContainsKey(columnCode));
		size_t offset = pvGetOffset(columnCode);
		MOMO_ASSERT(offset < mTotalSize);
		return offset;
	}

	template<typename Item>
	static Item& GetByOffset(Raw* raw, size_t offset) noexcept
	{
		//MOMO_ASSERT(offset < mTotalSize);
		//MOMO_ASSERT(offset % ItemTraits::template GetAlignment<Item>() == 0);
		return *pvGetItemPtr<Item, true>(raw, offset);
	}

	template<typename Item, typename ItemArg>
	void Assign(Raw* raw, size_t offset, ItemArg&& itemArg) const
	{
		ItemTraits::Assign(std::forward<ItemArg>(itemArg), GetByOffset<Item>(raw, offset));
	}

	size_t GetNumber(const Raw* raw) const noexcept
	{
		MOMO_STATIC_ASSERT(Settings::keepRowNumber);
		return internal::MemCopyer::FromBuffer<size_t>(raw);
	}

	void SetNumber(Raw* raw, size_t number) const noexcept
	{
		MOMO_STATIC_ASSERT(Settings::keepRowNumber);
		return internal::MemCopyer::ToBuffer(number, raw);
	}

	bool Contains(const ColumnInfo& columnInfo, size_t* resOffset = nullptr) const noexcept
	{
		ColumnCode columnCode = columnInfo.GetCode();
		std::pair<size_t, size_t> vertices = ColumnTraits::GetVertices(columnCode, mCodeParam);
		Addend addend1 = mAddends[vertices.first];
		Addend addend2 = mAddends[vertices.second];
		if (addend1 == zeroAddend || addend2 == zeroAddend)
			return false;
		if (!mColumnCodeSet.ContainsKey(columnCode))
			return false;
		if (resOffset != nullptr)
			*resOffset = Graph::GetEdgeValue(addend1, addend2);
		return true;
	}

	template<typename PtrVisitor>
	void VisitPointers(const Raw* raw, const PtrVisitor& ptrVisitor) const
	{
		pvVisitPointers(raw, ptrVisitor);
	}

	template<typename PtrVisitor>
	void VisitPointers(Raw* raw, const PtrVisitor& ptrVisitor) const
	{
		pvVisitPointers(raw, ptrVisitor);
	}

private:
	template<typename... Items>
	void pvAdd(const bool* columnMutables, const Column<Items>&... columns)
	{
		constexpr size_t columnCount = sizeof...(columns);
		size_t initColumnCount = GetCount();
		if (columnCount + initColumnCount > maxColumnCount)
			MOMO_THROW(std::logic_error("Too many columns"));
		std::array<ColumnCode, columnCount> columnCodes = {{ ColumnInfo::GetCode(columns)... }};
		Addends addends;
		size_t offset;
		size_t maxAlignment;
		size_t codeParam = mCodeParam;
		while (true)
		{
			std::fill(addends.begin(), addends.end(), Addend{zeroAddend});
			offset = mTotalSize;
			maxAlignment = mAlignment;
			if (pvFillAddends<Items...>(addends, offset, maxAlignment, codeParam, columnCodes.data()))
				break;
			++codeParam;
			if (codeParam > maxCodeParam)
				MOMO_THROW(std::runtime_error("Cannot add columns"));
		}
		FuncRecord funcRec;
		funcRec.columnIndex = initColumnCount;
		funcRec.rawItemsCreator = [] (MemManager& memManager, const ColumnRecord* columns,
			const DataColumnList* srcColumnList, const Raw* srcRaw, Raw* raw)
		{
			if (srcRaw == nullptr)
				pvCreate<Items...>(memManager, columns, nullptr, nullptr, raw);
			else if (srcColumnList == nullptr)
				pvCreate<Items...>(memManager, columns, nullptr, srcRaw, raw);
			else
				pvCreate<Items...>(memManager, columns, srcColumnList, srcRaw, raw);
		};
		funcRec.rawItemsDestroyer = [] (MemManager* memManager, const ColumnRecord* columns, Raw* raw) noexcept
			{ pvDestroy<void, Items...>(memManager, columns, raw); };
		mColumns.Reserve(initColumnCount + columnCount);
		mFuncRecords.Reserve(mFuncRecords.GetCount() + 1);
		mMutableOffsets.SetCount(internal::BitMath::GetWordCount(offset));
		auto fin = internal::Catcher::Finalize(&DataColumnList::template pvRemoveColumnCodes<columnCount>,
			*this, columnCodes);
		mColumnCodeSet.Insert(columnCodes.begin(), columnCodes.end());
		fin.Detach();
		mCodeParam = codeParam;
		mAddends = addends;
		mTotalSize = offset;
		mAlignment = maxAlignment;
		pvAddColumns(columnCodes.data(), columnMutables, columns...);
		mFuncRecords.AddBackNogrow(std::move(funcRec));
	}

	template<typename... Items>
	bool pvFillAddends(Addends& addends, size_t& offset, size_t& maxAlignment, size_t codeParam,
		const ColumnCode* columnCodes) const
	{
		Graph graph;
		for (const ColumnRecord& columnRec : mColumns)
		{
			std::pair<size_t, size_t> vertices = ColumnTraits::GetVertices(
				columnRec.GetCode(), codeParam);
			graph.AddEdges(vertices.first, vertices.second, columnRec.GetOffset());
		}
		return pvFillAddends<Items...>(addends, graph, offset, maxAlignment, codeParam, columnCodes);
	}

	template<typename... Items>
	static bool pvFillAddends(Addends& addends, Graph& graph, size_t& offset, size_t& maxAlignment,
		size_t codeParam, const ColumnCode* columnCodes)
	{
		pvAddEdges<void, Items...>(graph, offset, maxAlignment, codeParam, columnCodes);
		for (size_t v = 0; v < vertexCount; ++v)
		{
			if (addends[v] != zeroAddend)
				continue;
			if (!graph.FillAddends(addends.data(), v))
				return false;
		}
		return true;
	}

	template<typename Void, typename Item, typename... Items>
	static void pvAddEdges(Graph& graph, size_t& offset, size_t& maxAlignment, size_t codeParam,
		const ColumnCode* columnCodes)
	{
		constexpr size_t size = ItemTraits::template GetSize<Item>();
		constexpr size_t alignment = ItemTraits::template GetAlignment<Item>();
		MOMO_STATIC_ASSERT(internal::ObjectAlignmenter<Item>::Check(alignment, size));
		offset = internal::UIntMath<>::Ceil(offset, alignment);
		std::pair<size_t, size_t> vertices = ColumnTraits::GetVertices(*columnCodes, codeParam);
		graph.AddEdges(vertices.first, vertices.second, offset);
		offset += size;
		maxAlignment = internal::UIntMath<>::Max(maxAlignment, alignment);
		pvAddEdges<void, Items...>(graph, offset, maxAlignment, codeParam, columnCodes + 1);
	}

	template<typename Void>
	static void pvAddEdges(Graph& /*graph*/, size_t& /*offset*/, size_t& /*maxAlignment*/,
		size_t /*codeParam*/, const ColumnCode* /*columnCodes*/)
	{
	}

	template<size_t columnCount>
	void pvRemoveColumnCodes(const std::array<ColumnCode, columnCount>& columnCodes) noexcept
	{
		for (ColumnCode columnCode : columnCodes)
			mColumnCodeSet.Remove(columnCode);	// no throw
		mMutableOffsets.SetCount(internal::BitMath::GetWordCount(mTotalSize));
	}

	template<typename Item, typename... Items>
	void pvAddColumns(const ColumnCode* columnCodes, const bool* columnMutables,
		const Column<Item>& column, const Column<Items>&... columns) noexcept
	{
		size_t offset = pvGetOffset(*columnCodes);
		mColumns.AddBackNogrow(ColumnRecord(column, offset));
		if (*columnMutables)
			internal::BitMath::SetBit(mMutableOffsets.GetItems(), offset);
		pvAddColumns(columnCodes + 1, columnMutables + 1, columns...);
	}

	void pvAddColumns(const ColumnCode* /*columnCodes*/, const bool* /*columnMutables*/) noexcept
	{
	}

	MOMO_FORCEINLINE size_t pvGetOffset(ColumnCode columnCode) const noexcept
	{
		std::pair<size_t, size_t> vertices = ColumnTraits::GetVertices(columnCode, mCodeParam);
		Addend addend1 = mAddends[vertices.first];
		Addend addend2 = mAddends[vertices.second];
		MOMO_ASSERT(addend1 != zeroAddend && addend2 != zeroAddend);
		return Graph::GetEdgeValue(addend1, addend2);
	}

	template<typename Item, typename... Items, typename DataColumnListPtr, typename RawPtr>
	static void pvCreate(MemManager& memManager, const ColumnRecord* columns,
		DataColumnListPtr srcColumnList, RawPtr srcRaw, Raw* raw)
	{
		size_t offset = columns->GetOffset();
		Item* item = pvGetItemPtr<Item>(raw, offset);
		const Item* srcItem = nullptr;
		if MOMO_CONSTEXPR_IF (!std::is_same<RawPtr, std::nullptr_t>::value)
		{
			size_t srcOffset = offset;
			const DataColumnList* srcColumnListPtr = static_cast<const DataColumnList*>(srcColumnList);
			if (srcColumnListPtr == nullptr //std::is_same<DataColumnListPtr, std::nullptr_t>::value	// gcc 11
				|| srcColumnListPtr->Contains(*static_cast<const ColumnInfo*>(columns), &srcOffset))
			{
				srcItem = pvGetItemPtr<Item, true>(static_cast<const Raw*>(srcRaw), srcOffset);
			}
		}
		if (srcItem == nullptr)
			ItemTraits::Create(memManager, item);
		else
			ItemTraits::Copy(memManager, *srcItem, item);
		//item = pvGetItemPtr<Item, true>(raw, offset);
		auto fin = internal::Catcher::Finalize(&ItemTraits::template Destroy<Item>, &memManager, *item);
		pvCreate<Items...>(memManager, columns + 1, srcColumnList, srcRaw, raw);
		fin.Detach();
	}

	template<typename DataColumnListPtr, typename RawPtr>
	static void pvCreate(MemManager& /*memManager*/, const ColumnRecord* /*columns*/,
		DataColumnListPtr /*srcColumnList*/, RawPtr /*srcRaw*/, Raw* /*raw*/) noexcept
	{
	}

	template<typename Void, typename Item, typename... Items>
	static void pvDestroy(MemManager* memManager, const ColumnRecord* columns, Raw* raw) noexcept
	{
		size_t offset = columns->GetOffset();
		ItemTraits::Destroy(memManager, *pvGetItemPtr<Item, true>(raw, offset));
		pvDestroy<void, Items...>(memManager, columns + 1, raw);
	}

	template<typename Void>
	static void pvDestroy(MemManager* /*memManager*/, const ColumnRecord* /*columns*/,
		Raw* /*raw*/) noexcept
	{
	}

	void pvCreateRaw(MemManager& memManager, const DataColumnList* srcColumnList,
		const Raw* srcRaw, Raw* raw) const
	{
		size_t funcIndex = 0;
		auto fin = internal::Catcher::Finalize(&DataColumnList::pvDestroyRawExtraItems,
			*this, memManager, raw, funcIndex);
		size_t funcCount = mFuncRecords.GetCount();
		for (; funcIndex < funcCount; ++funcIndex)
		{
			const FuncRecord& funcRec = mFuncRecords[funcIndex];
			funcRec.rawItemsCreator(memManager, &mColumns[funcRec.columnIndex],
				srcColumnList, srcRaw, raw);
		}
		fin.Detach();
	}

	static void pvDestroyRawExtraItems(const DataColumnList& columnList,
		MemManager& memManager, Raw* raw, const size_t& lastFuncIndex) noexcept
	{
		for (size_t i = 0; i < lastFuncIndex; ++i)
		{
			const FuncRecord& funcRec = columnList.mFuncRecords[i];
			funcRec.rawItemsDestroyer(&memManager, &columnList.mColumns[funcRec.columnIndex], raw);
		}
	}

	template<typename QRaw, typename PtrVisitor>
	void pvVisitPointers(QRaw* raw, const PtrVisitor& ptrVisitor) const
	{
		for (const ColumnRecord& columnRec : mColumns)
			columnRec.Visit(pvGetBytePtr(raw, columnRec.GetOffset()), ptrVisitor);	//?
	}

	template<typename Item,
		bool isWithinLifetime = false,
		typename QRaw>
	static internal::ConstLike<Item, QRaw>* pvGetItemPtr(QRaw* raw, size_t offset) noexcept
	{
		return internal::PtrCaster::FromBytePtr<Item, isWithinLifetime, true>(
			pvGetBytePtr(raw, offset));
	}

	template<typename QRaw,
		typename QByte = internal::ConstLike<internal::Byte, QRaw>>
	static QByte* pvGetBytePtr(QRaw* raw, size_t offset) noexcept
	{
		return static_cast<QByte*>(raw) + offset;
	}

private:
	size_t mCodeParam;
	Addends mAddends;
	size_t mTotalSize;
	size_t mAlignment;
	ColumnCodeSet mColumnCodeSet;
	Columns mColumns;
	FuncRecords mFuncRecords;
	MutableOffsets mMutableOffsets;
};

template<typename TStruct,
	typename TColumnInfo = DataColumnInfo<TStruct>,
	typename TMemManager = MemManagerDefault,
	typename TSettings = DataSettings<>>
class DataColumnListStatic
{
public:
	typedef TStruct Struct;
	typedef TColumnInfo ColumnInfo;
	typedef TMemManager MemManager;
	typedef TSettings Settings;

	template<typename Item>
	using Column = typename ColumnInfo::template Column<Item>;

	typedef Struct Raw;

	MOMO_STATIC_ASSERT(internal::IsStructWithMembers<Struct>::value);

private:
	typedef internal::ObjectManager<Raw, MemManager> RawManager;

	typedef internal::NestedArrayIntCap<0, ColumnInfo, MemManager> Columns;

	typedef std::array<internal::BitMath::Word,
		internal::BitMath::GetWordCount(sizeof(Struct))> MutableOffsets;

public:
	explicit DataColumnListStatic(MemManager memManager = MemManager())
		: mColumns(std::move(memManager))
	{
		ResetMutable();
	}

	DataColumnListStatic(DataColumnListStatic&& columnList) noexcept
		: mColumns(std::move(columnList.mColumns)),
		mMutableOffsets(columnList.mMutableOffsets)
	{
	}

	DataColumnListStatic(const DataColumnListStatic& columnList)
		: mColumns(columnList.mColumns),
		mMutableOffsets(columnList.mMutableOffsets)
	{
	}

	~DataColumnListStatic() noexcept = default;

	DataColumnListStatic& operator=(const DataColumnListStatic&) = delete;

	const MemManager& GetMemManager() const noexcept
	{
		return mColumns.GetMemManager();
	}

	MemManager& GetMemManager() noexcept
	{
		return mColumns.GetMemManager();
	}

	template<typename... Items>
	void SetMutable(const Column<Items>&... columns)
	{
		pvSetMutable(columns...);
	}

	void ResetMutable() noexcept
	{
		std::fill(mMutableOffsets.begin(), mMutableOffsets.end(), internal::BitMath::Word{});
	}

	bool IsMutable(size_t offset) const noexcept
	{
		MOMO_ASSERT(offset < sizeof(Struct));
		return internal::BitMath::GetBit(mMutableOffsets.data(), offset);
	}

	size_t GetTotalSize() const noexcept
	{
		return sizeof(Struct) + (Settings::keepRowNumber ? sizeof(size_t) : 0);
	}

	size_t GetAlignment() const noexcept
	{
		return RawManager::alignment;
	}

	void CreateRaw(MemManager& memManager, Raw* raw) const
	{
		(typename RawManager::template Creator<>(memManager))(raw);
	}

	void CreateRaw(MemManager& memManager, Raw&& srcRaw, Raw* raw) const
	{
		(typename RawManager::template Creator<Raw&&>(memManager, std::move(srcRaw)))(raw);
	}

	void DestroyRaw(MemManager* memManager, Raw* raw) const noexcept
	{
		RawManager::Destroyer::Destroy(memManager, *raw);
	}

	void ImportRaw(MemManager& memManager, const DataColumnListStatic& /*srcColumnList*/,
		const Raw* srcRaw, Raw* raw) const
	{
		RawManager::Copy(memManager, *srcRaw, raw);
	}

	template<bool extraCheck = true,
		typename Item>
	MOMO_FORCEINLINE size_t GetOffset(const Column<Item>& column) const noexcept
	{
		return ColumnInfo::GetStaticOffset(column);
	}

	template<typename Item>
	static Item& GetByOffset(Raw* raw, size_t offset) noexcept
	{
		//MOMO_ASSERT(offset < sizeof(Struct));
		//MOMO_ASSERT(offset % internal::ObjectAlignmenter<Item>::alignment == 0);
		return *internal::PtrCaster::FromBytePtr<Item, true, true>(pvGetBytePtr(raw, offset));
	}

	template<typename Item, typename ItemArg>
	void Assign(Raw* raw, size_t offset, ItemArg&& itemArg) const
	{
		GetByOffset<Item>(raw, offset) = std::forward<ItemArg>(itemArg);
	}

	size_t GetNumber(const Raw* raw) const noexcept
	{
		MOMO_STATIC_ASSERT(Settings::keepRowNumber);
		return internal::MemCopyer::FromBuffer<size_t>(pvGetBytePtr(raw, sizeof(Struct)));
	}

	void SetNumber(Raw* raw, size_t number) const noexcept
	{
		MOMO_STATIC_ASSERT(Settings::keepRowNumber);
		internal::MemCopyer::ToBuffer(number, pvGetBytePtr(raw, sizeof(Struct)));
	}

	bool Contains(const ColumnInfo& columnInfo, size_t* resOffset = nullptr) const noexcept
	{
		if (resOffset != nullptr)
			*resOffset = columnInfo.GetStaticOffset();
		return true;
	}

	template<typename Item, typename... Items>
	void PrepareForVisitors(const Column<Item>& column, const Column<Items>&... columns)	//?
	{
		constexpr size_t columnCount = 1 + sizeof...(columns);
		mColumns.Reserve(columnCount);
		mColumns.Clear(false);
		pvAddColumns(column, columns...);
	}

	template<typename PtrVisitor>
	void VisitPointers(const Raw* raw, const PtrVisitor& ptrVisitor) const
	{
		pvVisitPointers(raw, ptrVisitor);
	}

	template<typename PtrVisitor>
	void VisitPointers(Raw* raw, const PtrVisitor& ptrVisitor) const
	{
		pvVisitPointers(raw, ptrVisitor);
	}

private:
	template<typename Item, typename... Items>
	void pvSetMutable(const Column<Item>& column, const Column<Items>&... columns)
	{
		internal::BitMath::SetBit(mMutableOffsets.data(), GetOffset(column));
		pvSetMutable(columns...);
	}

	void pvSetMutable() noexcept
	{
	}

	template<typename Item, typename... Items>
	void pvAddColumns(const Column<Item>& column, const Column<Items>&... columns) noexcept
	{
		mColumns.AddBackNogrow(ColumnInfo(column));
		pvAddColumns(columns...);
	}

	void pvAddColumns() noexcept
	{
	}

	template<typename QRaw, typename PtrVisitor>
	void pvVisitPointers(QRaw* raw, const PtrVisitor& ptrVisitor) const
	{
		if (mColumns.IsEmpty())
			MOMO_THROW(std::logic_error("Not prepared for visitors"));
		for (const ColumnInfo& columnInfo : mColumns)
			columnInfo.Visit(pvGetBytePtr(raw, columnInfo.GetStaticOffset()), ptrVisitor);
	}

	template<typename QRaw>
	static internal::ConstLike<internal::Byte, QRaw>* pvGetBytePtr(QRaw* raw, size_t offset) noexcept
	{
		return internal::PtrCaster::ToBytePtr(raw) + offset;
	}

private:
	Columns mColumns;
	MutableOffsets mMutableOffsets;
};

template<typename TStruct>
using DataColumnListNative = DataColumnListStatic<TStruct, DataColumnInfoNative<TStruct>>;

} // namespace momo

#endif // MOMO_INCLUDE_GUARD_DATA_COLUMN
