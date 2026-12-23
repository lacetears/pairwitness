#!/bin/sh
set -eu
# Use the matching Clang tools from Xcode or a Linux LLVM installation.
directory=$(mktemp -d)
echo "Profile directory $directory"
if [ "$(uname -s)" = Darwin ]; then
    PATH="$PATH:$(dirname "$(xcrun --find llvm-cov)")"
fi
clang++ -std=c++20 -Iinclude -O2 -pthread -fprofile-instr-generate -fcoverage-mapping \
    src/solver.cpp src/cli.cpp -o "$directory/measured"
awk 'BEGIN{print "id,currency,amount_minor,date,reference"; for(i=1;i<=1000;i++)print i",USD,"i",2026-01-01,"}' > "$directory/rows"
LLVM_PROFILE_FILE="$directory/data.raw" "$directory/measured" "$directory/rows" "$directory/rows" > /dev/null
llvm-profdata merge -sparse "$directory/data.raw" -o "$directory/data.profdata"
llvm-cov show "$directory/measured" -instr-profile="$directory/data.profdata" src/solver.cpp > "$directory/profile.txt"
grep -E 'auto a = arcs\[i\]|price\[i\] \+=|while \(augment\(\)\)|auto label = components' "$directory/profile.txt" || true
