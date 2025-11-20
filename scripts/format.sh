#!/usr/bin/env bash
# This script runs astyle_py using the rules from the user's IDF_PATH.
set -e # Exit on error

# Check if IDF_PATH is set
if [ -z "$IDF_PATH" ]; then
  echo "Error: IDF_PATH is not set. Please source your ESP-IDF export script (e.g., 'source $HOME/esp/esp-idf/export.sh')."
  exit 1
fi

# Find the rules file
ASTYLE_RULES="$IDF_PATH/tools/ci/astyle-rules.yml"
if [ ! -f "$ASTYLE_RULES" ]; then
    echo "Error: astyle-rules.yml not found at $ASTYLE_RULES"
    exit 1
fi

# Run astyle_py on the files passed by pre-commit
astyle_py --rules="$ASTYLE_RULES" "$@"
