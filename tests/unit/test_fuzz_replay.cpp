/**
 * @file
 *
 * The fuzzers' seeds, run by the ordinary suite.
 *
 * Building a fuzzer needs clang and running one needs time, so neither is part
 * of a test run. The harness itself is a function that takes bytes, and what
 * it promises about its seeds does not need a fuzzer to check: each is run
 * here, through the harness as it stands. A harness that finds something
 * aborts, which is this binary failing.
 *
 * Copyright 2026 by Corey Pennycuff
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#define LLVMFuzzerTestOneInput fuzz_one_pattern
#include "../fuzz/fuzz_pattern.cpp"
#undef LLVMFuzzerTestOneInput
#define LLVMFuzzerTestOneInput fuzz_one_run
#include "../fuzz/fuzz_run.cpp"
#undef LLVMFuzzerTestOneInput

namespace {

/** Run every seed of one harness, and say how many there were. */
size_t replay(
    const std::string & name, int (*harness)(const uint8_t *, size_t)) {
  std::vector<std::filesystem::path> seeds;
  for (const auto & entry :
      std::filesystem::directory_iterator("tests/fuzz/corpus/" + name)) {
    // The rest is whatever a campaign on this machine left behind.
    if (entry.path().extension() == ".seed") {
      seeds.push_back(entry.path());
    }
  }
  std::sort(seeds.begin(), seeds.end());
  for (const auto & path : seeds) {
    SCOPED_TRACE(path.string());
    std::ifstream in(path, std::ios::binary);
    std::vector<char> bytes(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_FALSE(bytes.empty());
    // Named before it is run: an abort takes the trace with it.
    printf("  %s\n", path.string().c_str());
    fflush(stdout);
    harness(reinterpret_cast<const uint8_t *>(bytes.data()), bytes.size());
  }
  return seeds.size();
}

TEST(FuzzReplay, Pattern) {
  EXPECT_GE(replay("pattern", fuzz_one_pattern), 8u);
}

TEST(FuzzReplay, Run) {
  EXPECT_GE(replay("run", fuzz_one_run), 30u);
}

} // namespace

int main(int argc, char ** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
