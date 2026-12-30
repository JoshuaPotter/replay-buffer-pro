// Unit tests for swapFiles. Built only with -DENABLE_TESTS=ON.

#include "utils/file-swap.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using ReplayBufferPro::FileSwap;
using ReplayBufferPro::swapFiles;

namespace
{
  int failures = 0;
  fs::path root;

  void expect(bool ok, const char *what)
  {
    if (ok)
      return;
    ++failures;
    std::printf("FAIL %s\n", what);
  }

  void write(const fs::path &path, const char *text)
  {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << text;
  }

  std::string read(const fs::path &path)
  {
    std::ostringstream text;
    text << std::ifstream(path).rdbuf();
    return text.str();
  }

  FileSwap item(const char *name)
  {
    const fs::path target = root / name;
    return {target.string() + ".new", target, target.string() + ".old"};
  }

  void reset()
  {
    fs::remove_all(root);
    fs::create_directories(root);
  }
} // namespace

int main()
{
  root = fs::temp_directory_path() / "rbp-file-swap-test";

  // Replaces one file and adds another
  reset();
  write(root / "a", "old a");
  write(root / "a.new", "new a");
  write(root / "b.new", "new b");
  expect(swapFiles({item("a"), item("b")}).empty(), "swap succeeds");
  expect(read(root / "a") == "new a" && read(root / "b") == "new b", "new files in place");
  expect(read(root / "a.old") == "old a" && !fs::exists(root / "b.old"), "old file kept as the backup");

  // A leftover backup is replaced
  write(root / "a.new", "newer a");
  expect(swapFiles({item("a")}).empty(), "second swap succeeds");
  expect(read(root / "a") == "newer a" && read(root / "a.old") == "new a", "leftover backup replaced");

  // Folders
  reset();
  write(root / "x.plugin/Contents/bin", "old");
  write(root / "x.plugin.new/Contents/bin", "new");
  expect(swapFiles({item("x.plugin")}).empty(), "folder swap succeeds");
  expect(read(root / "x.plugin/Contents/bin") == "new" && read(root / "x.plugin.old/Contents/bin") == "old",
         "folder swapped");

  // Nothing is touched when a staged file is missing
  reset();
  write(root / "a", "old a");
  write(root / "a.new", "new a");
  write(root / "b", "old b");
  expect(!swapFiles({item("a"), item("b")}).empty(), "missing staged file fails");
  expect(read(root / "a") == "old a" && read(root / "b") == "old b", "nothing moved");

  // A failure part way puts everything back: c's backup folder doesn't exist
  reset();
  write(root / "a", "old a");
  write(root / "a.new", "new a");
  write(root / "b.new", "new b");
  write(root / "c", "old c");
  write(root / "c.new", "new c");
  FileSwap unreachable = item("c");
  unreachable.backup = root / "missing" / "c.old";
  expect(!swapFiles({item("a"), item("b"), unreachable}).empty(), "unreachable backup fails");
  expect(read(root / "a") == "old a" && read(root / "c") == "old c" && !fs::exists(root / "b"), "rolled back");

  // The new version can't be moved in: d's folder doesn't exist
  reset();
  write(root / "a", "old a");
  write(root / "a.new", "new a");
  write(root / "d.new", "new d");
  FileSwap noFolder = item("d");
  noFolder.target = root / "missing" / "d";
  expect(!swapFiles({item("a"), noFolder}).empty(), "missing target folder fails");
  expect(read(root / "a") == "old a" && read(root / "a.new") == "new a", "rolled back to staged");

  fs::remove_all(root);
  std::printf("%d failures\n", failures);
  return failures == 0 ? 0 : 1;
}
