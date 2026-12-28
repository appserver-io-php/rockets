--TEST--
TLS: host names (SNI) and protocols (ALPN)
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
function attempt(string $title, int $sctx, int $cctx, string $host): void {
    [$server, $client] = tls_pair($sctx, $cctx);
    $result = handshake($server, $client, $host);
    if ($result === 'ok') {
        $info = rockets_SSL_get_info($server);
        $result = "ok, host '$info[host]', protocol '$info[alpn]'";
    }
    echo "$title: $result\n";
}
$ctx = server_ctx();
$example = server_ctx('example');
$foreign = server_ctx('foreign');
var_dump(rockets_SSL_CTX_add_host($ctx, 'bad.example.test', $foreign), rockets_SSL_CTX_add_host($ctx, '*.example.test', $example));
var_dump(rockets_SSL_CTX_set_alpn_protos($ctx, ['h2', 'http/1.1']));
var_dump(rockets_SSL_CTX_free($example), rockets_SSL_CTX_free($foreign)); // the hosts are still there
$old = client_ctx();
rockets_SSL_CTX_set_alpn_protos($old, ['http/1.0', 'http/1.1']);
$new = client_ctx();
rockets_SSL_CTX_set_alpn_protos($new, ['http/1.1', 'h2']);
$other = client_ctx();
rockets_SSL_CTX_set_alpn_protos($other, ['imap']);
attempt('no protocol', $ctx, client_ctx(), 'localhost');
attempt('old', $ctx, $old, 'www.example.test');
attempt('new', $ctx, $new, 'WWW.Example.Test');
attempt('other', $ctx, $other, 'www.example.test');
attempt('exact name before wildcard', $ctx, $new, 'bad.example.test');
attempt('wildcard is one label', $ctx, $new, 'a.b.example.test');
attempt('IP address', $ctx, $new, '127.0.0.1');

// The certificates of clients are checked with the settings of the first context, whatever the host is.
$strict = server_ctx();
rockets_SSL_CTX_load_verify_locations($strict, CERTIFICATES . 'ca.crt');
rockets_SSL_CTX_set_verify($strict, ROCKETS_SSL_VERIFY_PEER | ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT);
rockets_SSL_CTX_add_host($strict, '*.example.test', server_ctx('example'));
$known = client_ctx();
rockets_SSL_CTX_use_certificate_file($known, CERTIFICATES . 'client.crt');
rockets_SSL_CTX_use_PrivateKey_file($known, CERTIFICATES . 'client.key');
attempt('client with certificate', $strict, $known, 'www.example.test');
attempt('client without', $strict, client_ctx(), 'www.example.test');

$a = server_ctx();
$b = server_ctx();
rockets_SSL_CTX_add_host($a, 'x', $b);
thrown(fn() => rockets_SSL_CTX_add_host($b, 'y', server_ctx()));
thrown(fn() => rockets_SSL_CTX_add_host(server_ctx(), 'y', $a));
thrown(fn() => rockets_SSL_CTX_add_host($a, 'y', $a));
thrown(fn() => rockets_SSL_CTX_add_host($a, '', $b));
thrown(fn() => rockets_SSL_CTX_set_alpn_protos($a, []));
thrown(fn() => rockets_SSL_CTX_set_alpn_protos($a, ['']));
thrown(fn() => rockets_SSL_CTX_set_alpn_protos($a, [str_repeat('x', 256)]));
thrown(fn() => rockets_SSL_CTX_set_alpn_protos($a, [2]));
?>
--EXPECTF--
int(0)
int(0)
int(0)
int(0)
int(0)
no protocol: ok, host 'localhost', protocol ''
old: ok, host 'www.example.test', protocol 'http/1.1'
new: ok, host 'WWW.Example.Test', protocol 'h2'
other: server: no application protocol, client: tlsv1 alert no application protocol
exact name before wildcard: server: tlsv1 alert unknown ca, client: certificate verify failed: self-signed certificate
wildcard is one label: server: %s alert bad certificate, client: certificate verify failed: hostname mismatch
IP address: ok, host '', protocol 'h2'
client with certificate: ok, host 'www.example.test', protocol ''
client without: server: peer did not return a certificate, client: ok
Error: The TLS context has been used and cannot be changed any more
ValueError: rockets_SSL_CTX_add_host(): Argument #3 ($host_ctx) must not have hosts itself
ValueError: rockets_SSL_CTX_add_host(): Argument #3 ($host_ctx) must be another context
ValueError: rockets_SSL_CTX_add_host(): Argument #2 ($name) must not be empty
ValueError: rockets_SSL_CTX_set_alpn_protos(): Argument #2 ($protocols) must not be empty
ValueError: rockets_SSL_CTX_set_alpn_protos(): Argument #2 ($protocols) must contain only names of 1 to 255 bytes
ValueError: rockets_SSL_CTX_set_alpn_protos(): Argument #2 ($protocols) must contain only names of 1 to 255 bytes
TypeError: rockets_SSL_CTX_set_alpn_protos(): Argument #2 ($protocols) must contain only strings, int given
