#!/bin/sh
# Makes the Ed25519 key that signs releases. Run it once, in a terminal (it asks for a
# passphrase). Queenfisher only announces releases signed with a key in releaseKeys
# (src/core/AppUpdate.cpp), so back up the key and its passphrase: without them, no
# installed copy hears of a new release.
set -eu
key=${QF_RELEASE_KEY:-$HOME/.config/queenfisher-release/release-key.pem}
if [ -e "$key" ]; then
    echo "$key already exists."
    exit 1
fi
mkdir -p "$(dirname "$key")"
chmod 700 "$(dirname "$key")"
umask 077
openssl genpkey -algorithm ed25519 -aes-256-cbc -out "$key"
echo "Now the passphrase once more, to read out the public key:"
openssl pkey -in "$key" -pubout -outform DER | tail -c 32 | od -An -tx1 | tr -d ' \n' > "$key.pub.hex"
echo
echo "Private key (keep it secret, back it up): $key"
echo "Public key, for releaseKeys in src/core/AppUpdate.cpp: $(cat "$key.pub.hex")"
