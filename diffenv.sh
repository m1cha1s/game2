#!/bin/sh

printenv > a

source ./macos_env.sh

printenv > b

diff a b

rm a b
