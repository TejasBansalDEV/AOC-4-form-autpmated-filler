#!/bin/sh
# Client files must stay out of git. The blank form of 2015 is the only PDF.
bad=$(git ls-files -co --exclude-standard | grep -iE '\.(xlsx?|xlsm|ods|docx|csv|zip|xml|html?|jpe?g|png|tiff?|bmp|pdf)$|AOC4-Data|filings/' | grep -v '^app/res/aoc4-2015\.pdf$')
if [ -n "$bad" ]; then echo "Client files in git: $bad"; exit 1; fi
echo "No client files in git."
