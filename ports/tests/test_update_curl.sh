#!/bin/sh
# A curl stand-in. Its only input is the request on stdin and its output is a response body plus write-out.
set -eu
case "$*" in *test_bearer_5*) exit 2 ;; esac
test -z "${UMVC2_UPDATE_TOKEN+x}"
test -z "${LD_LIBRARY_PATH+x}"
IFS= read -r request
IFS= read -r accept
auth=
IFS= read -r auth || true
case "$request" in
    'url = "https://api.github.com/repos/djultra64/UMVC2/releases"')
        test "$accept" = 'header = "Accept: application/vnd.github+json"'
        test "$auth" = 'header = "Authorization: Bearer test_bearer_5"'
        printf '[]\n200\n\n'
        ;;
    'url = "https://api.github.com/repos/djultra64/UMVC2/releases/assets/123"')
        test "$accept" = 'header = "Accept: application/octet-stream"'
        test "$auth" = 'header = "Authorization: Bearer test_bearer_5"'
        printf '\n302\nhttps://release-assets.githubusercontent.com/signed\n'
        ;;
    'url = "https://release-assets.githubusercontent.com/signed"')
        test "$accept" = 'header = "Accept: application/octet-stream"'
        test -z "$auth"
        printf 'package-data\n200\n\n'
        ;;
    'url = "https://api.github.com/private"')
        test -z "$auth"
        printf 'not found\n404\n\n'
        ;;
    'url = "https://api.github.com/rate"')
        printf 'rate limit\n429\n\n'
        ;;
    'url = "https://api.github.com/offline"')
        exit 7
        ;;
    'url = "https://api.github.com/other-host"')
        printf '\n302\nhttps://example.invalid/file\n'
        ;;
    *)
        exit 22
        ;;
esac
