#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Tells whether a nightly run of a workflow has nothing to do: prints "true" if
# an earlier run of the same workflow on main succeeded for the same commit,
# else "false". Runs for pull requests do not count. If GitHub does not answer,
# the result is "false": when in doubt, everything is checked again.
#
# Usage: already-checked.sh WORKFLOW_FILE (such as build.yml)
# Needs GH_TOKEN with "actions: read", GITHUB_REPOSITORY and GITHUB_SHA.

set -euo pipefail

runs=$(gh api "repos/$GITHUB_REPOSITORY/actions/workflows/$1/runs?branch=main&head_sha=$GITHUB_SHA&status=success&per_page=100" \
	--jq '[.workflow_runs[] | select(.event != "pull_request")] | length') || runs=0
if [ "$runs" -gt 0 ]; then echo true; else echo false; fi
