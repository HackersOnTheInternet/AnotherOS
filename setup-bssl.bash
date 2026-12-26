#!/usr/bin/env bash
git clone https://www.bearssl.org/git/BearSSL bearssl
make -C bearssl
./bearssl/build/brssl ta /etc/ssl/certs/ca-certificates.crt > src/trust_anchors.h