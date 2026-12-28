--TEST--
TLS: post-quantum key exchange and certificates
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php
if (!function_exists("rockets_SSL_new")) die("skip built without TLS");
if (rockets_SSL_CTX_set_groups(rockets_SSL_CTX_new(), 'X25519MLKEM768') !== 0) die("skip needs OpenSSL 3.5");
?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
const HYBRID = 'X25519MLKEM768';
function attempt(string $title, int $sctx, int $cctx): void {
    [$server, $client] = tls_pair($sctx, $cctx);
    $result = handshake($server, $client);
    if ($result === 'ok') {
        $info = rockets_SSL_get_info($client);
        $result = "$info[version] $info[group]" . (transfer($server, $client, 'data') === 'data' ? '' : ' BROKEN');
    }
    echo "$title: $result\n";
}
function with_groups(int $ctx, string $groups): int {
    rockets_SSL_CTX_set_groups($ctx, $groups) === 0 || die(rockets_SSL_error());
    return $ctx;
}
$strict = with_groups(server_ctx(), HYBRID);
rockets_SSL_CTX_set_min_proto_version($strict, ROCKETS_TLS1_3);
attempt('default', server_ctx(), client_ctx());
attempt('old client', server_ctx(), with_groups(client_ctx(), 'X25519'));
attempt('strict server', $strict, client_ctx());
attempt('strict server, old client', $strict, with_groups(client_ctx(), 'X25519'));

$trusting = rockets_SSL_CTX_new();
rockets_SSL_CTX_load_verify_locations($trusting, CERTIFICATES . 'ml-dsa.crt');
attempt('ML-DSA certificate', server_ctx('ml-dsa'), $trusting);
attempt('ML-DSA certificate, unknown', server_ctx('ml-dsa'), client_ctx());

$ctx = rockets_SSL_CTX_new();
var_dump(rockets_SSL_CTX_set_groups($ctx, 'nonsense'), rockets_SSL_error() !== '');
thrown(fn() => rockets_SSL_CTX_set_groups($ctx, ''));
thrown(fn() => rockets_SSL_CTX_set_groups($ctx, "X25519\0"));
?>
--EXPECTF--
default: TLSv1.3 X25519MLKEM768
old client: TLSv1.3 %r[xX]25519%r
strict server: TLSv1.3 X25519MLKEM768
strict server, old client: server: %s, client: %s handshake failure
ML-DSA certificate: TLSv1.3 X25519MLKEM768
ML-DSA certificate, unknown: server: tlsv1 alert unknown ca, client: certificate verify failed: self-signed certificate
int(-1)
bool(true)
ValueError: rockets_SSL_CTX_set_groups(): Argument #2 ($groups) must not be empty
ValueError: rockets_SSL_CTX_set_groups(): Argument #2 ($groups) must not contain any null bytes
