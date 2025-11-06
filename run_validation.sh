#!/bin/sh

set -e

source macos_env.sh

./build_macos.sh validation

./game2
