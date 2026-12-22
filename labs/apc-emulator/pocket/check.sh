#!/bin/bash
export PLAYWRIGHT_BROWSERS_PATH=/opt/playwright
python3 check.py "$@"
