#!/bin/bash
# Starts the setup. The same as a double click on "Install Twisted Metal"
exec "$(dirname "$(readlink -f "$0")")/setup/setup.sh" "$@"
