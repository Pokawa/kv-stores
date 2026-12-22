#!/bin/bash
mkdir -p bin/main/java/
mkdir -p bin/test/java/
cp -r build/classes/java/main/* bin/main/java/
cp -r build/classes/java/test/* bin/test/java/
