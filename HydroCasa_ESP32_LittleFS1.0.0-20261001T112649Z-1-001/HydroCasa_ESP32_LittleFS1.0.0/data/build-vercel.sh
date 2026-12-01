#!/bin/sh
set -eu

rm -rf dist
mkdir dist
find . -maxdepth 1 -type f \
  \( -name '*.html' -o -name '*.css' -o -name '*.js' -o -name '*.svg' \
     -o -name '*.png' -o -name '*.webp' -o -name '*.jpg' -o -name '*.jpeg' \
     -o -name 'robots.txt' -o -name 'sitemap.xml' \) \
  ! -name '.*' ! -name '*.test.js' -exec cp {} dist/ \;
