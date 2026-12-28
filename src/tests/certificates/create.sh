#!/bin/sh
# Creates the certificates for the tests. They are valid for 100 years and good for nothing else:
# the private keys are public. Needs OpenSSL 3, the program can be given with OPENSSL=...
set -e
cd "$(dirname "$0")"
OPENSSL=${OPENSSL:-openssl}

create() { # name, subject, issuer or nothing, extensions...
    name=$1 subject=$2 issuer=$3; shift 3
    set -- "$@" -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -days 36500 -subj "/CN=$subject"
    [ -z "$issuer" ] || set -- "$@" -CA "$issuer.crt" -CAkey "$issuer.key"
    "$OPENSSL" req -x509 "$@" -keyout "$name.key" -out "$name.crt" 2>/dev/null
}
create ca 'rockets test authority' '' -addext keyUsage=critical,keyCertSign
create between 'rockets test intermediate authority' ca -addext basicConstraints=critical,CA:TRUE -addext keyUsage=critical,keyCertSign
create server localhost between -addext basicConstraints=critical,CA:FALSE -addext subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1
create example '*.example.test' ca -addext basicConstraints=critical,CA:FALSE -addext 'subjectAltName=DNS:example.test,DNS:*.example.test'
create client 'client 1' ca -addext basicConstraints=critical,CA:FALSE -addext extendedKeyUsage=clientAuth
create foreign localhost '' -addext subjectAltName=DNS:localhost
# post-quantum signature, needs OpenSSL 3.5
"$OPENSSL" req -x509 -newkey ML-DSA-65 -nodes -days 36500 -subj /CN=localhost -addext subjectAltName=DNS:localhost \
    -keyout ml-dsa.key -out ml-dsa.crt 2>/dev/null
cat between.crt >> server.crt # a chain
"$OPENSSL" ec -aes256 -passout pass:rockets -in server.key -out encrypted.key 2>/dev/null
rm between.key between.crt ca.key
