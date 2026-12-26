#!/bin/sh
# Checks that need no hardware. Needs g++.
# The radio messages and the payload formatter are tested in the receiver's repository.
set -e
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
g++ -std=c++11 -O2 -Wall -Wextra tests/test_trip_log.cpp -o "$out/log"
"$out/log"
# The sketch itself, with stand-ins for the chips on its wires and for sensor_node.h
cp firmware/shipment_logger/*.h tests/test_sketch.cpp "$out"
cp tests/fake_node/*.h "$out"
cp firmware/shipment_logger/shipment_logger.ino "$out/shipment_logger.cpp"
g++ -std=c++11 -O2 -Wall -Wextra -Wno-unused-parameter -I"$out" "$out/test_sketch.cpp" -o "$out/sketch"
"$out/sketch"
