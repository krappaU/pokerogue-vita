# SPDX-License-Identifier: AGPL-3.0-only
# Sourced by the scripts that run Docker containers on the checkout: run them as the calling user,
# so what they write (build folders, .cache) belongs to that user rather than root. HOME is /tmp
# (the user has no home in the image; Mesa and the tools keep their caches there).
# shellcheck shell=bash
# shellcheck disable=SC2034 # used by the scripts that source this
DOCKER_USER=(--user "$(id -u):$(id -g)" -e HOME=/tmp)
