#  This file is part of the https://github.com/morzhovets/momo
#  project, distributed under the MIT License. See
#  https://github.com/morzhovets/momo/blob/master/LICENSE
#  for details.

cmake_minimum_required(VERSION 3.23...4.4)

project(momo
  VERSION 4.0
  HOMEPAGE_URL "https://github.com/morzhovets/momo/tree/master"
  LANGUAGES CXX)

option(MOMO_INSTALL "Install momo" ${PROJECT_IS_TOP_LEVEL})
option(MOMO_TEST "Build momo tests" OFF)

add_library(momo INTERFACE)
add_library(momo::momo ALIAS momo)

target_sources(momo
  INTERFACE
    FILE_SET HEADERS
    BASE_DIRS include
    FILES
      include/momo/Array.h
      include/momo/ArrayUtility.h
      include/momo/DataColumn.h
      include/momo/DataIndexes.h
      include/momo/DataRow.h
      include/momo/DataSelection.h
      include/momo/DataTable.h
      include/momo/FunctionUtility.h
      include/momo/HashListMap.h
      include/momo/HashListSet.h
      include/momo/HashMap.h
      include/momo/HashMultiMap.h
      include/momo/HashSet.h
      include/momo/HashSorter.h
      include/momo/HashTraits.h
      include/momo/IteratorUtility.h
      include/momo/KeyUtility.h
      include/momo/MapUtility.h
      include/momo/MemManager.h
      include/momo/MemManagerDict.h
      include/momo/MemPool.h
      include/momo/MergeArray.h
      include/momo/MergeMap.h
      include/momo/MergeSet.h
      include/momo/MergeTraits.h
      include/momo/ObjectManager.h
      include/momo/RadixSorter.h
      include/momo/SegmentedArray.h
      include/momo/SemiList.h
      include/momo/SetUtility.h
      include/momo/TreeMap.h
      include/momo/TreeSet.h
      include/momo/TreeTraits.h
      include/momo/UserSettings.h
      include/momo/Utility.h
      include/momo/Version.h
      include/momo/details/ArrayBucket.h
      include/momo/details/BucketUtility.h
      include/momo/details/HashBucketLim4.h
      include/momo/details/HashBucketLimP.h
      include/momo/details/HashBucketLimP1.h
      include/momo/details/HashBucketLimP4.h
      include/momo/details/HashBucketOne.h
      include/momo/details/HashBucketOpen2N2.h
      include/momo/details/HashBucketOpen8.h
      include/momo/details/HashBucketOpenN1.h
      include/momo/details/HashBucketUnlimP.h
      include/momo/details/ListChunker.h
      include/momo/details/MemChunker.h
      include/momo/details/TreeNode.h
      include/momo/stdish/all.h
      include/momo/stdish/map.h
      include/momo/stdish/node_handle.h
      include/momo/stdish/pool_allocator.h
      include/momo/stdish/segmented_vector.h
      include/momo/stdish/semi_list.h
      include/momo/stdish/set.h
      include/momo/stdish/unordered_map.h
      include/momo/stdish/unordered_multimap.h
      include/momo/stdish/unordered_set.h
      include/momo/stdish/vector.h
)

target_compile_features(momo INTERFACE cxx_std_23)

if(MOMO_INSTALL)
  install(TARGETS momo FILE_SET HEADERS)
endif()

if(MOMO_TEST AND PROJECT_IS_TOP_LEVEL)
  add_subdirectory(test)
endif()
