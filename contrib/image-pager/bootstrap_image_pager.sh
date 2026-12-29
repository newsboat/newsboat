#!/bin/bash

# Set the classpath to the directory containing the script
classpath="$(dirname "$0")"

# Run the Scala program directly.
exec scala -classpath "$classpath" imagePager "$@"
