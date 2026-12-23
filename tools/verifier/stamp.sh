#!/usr/bin/env bash
# Identifies the sources that the web verifier is built from. The version line is left out, because a new
# release alone does not change how marks are read.
cd "$(dirname "$0")/../.."
{ grep -v 'kDefaultEngineVersion = ' wauvio/core/watermark.hpp; cat tools/verifier/verifier.cpp tools/verifier/worker.js; } |
    cksum | tr ' ' '-'
