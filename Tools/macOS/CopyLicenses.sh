#!/bin/sh
# Copies the license files of BeesNES and of the third-party code it contains into BeesNES.app/Contents/Resources/Licenses.
# Run by the "Copy Licenses" build phase of the "BeesNES macOS" target.  The phase's input files (after this script, which is
# input 0) are copied, in order, to its output files, so the list of licenses is kept in one place:  the build phase.
set -eu

iIn=1
iOut=0
while [ "$iOut" -lt "${SCRIPT_OUTPUT_FILE_COUNT:-0}" ]; do
	eval "sSrc=\${SCRIPT_INPUT_FILE_$iIn}"
	eval "sDst=\${SCRIPT_OUTPUT_FILE_$iOut}"
	mkdir -p "$(dirname "$sDst")"
	cp -f "$sSrc" "$sDst"
	iIn=$((iIn + 1))
	iOut=$((iOut + 1))
done
