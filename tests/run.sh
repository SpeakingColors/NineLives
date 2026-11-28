#!/bin/sh
# Builds and runs the engine tests with the address and undefined-behaviour sanitizers.
set -e
cd "$(dirname "$0")/.."
${CXX:-g++} -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -Iinclude tests/core_test.cpp -o /tmp/nl_core_test
/tmp/nl_core_test
