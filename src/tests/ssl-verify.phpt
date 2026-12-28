--TEST--
TLS: certificates are checked
--EXTENSIONS--
sockets
rockets
--SKIPIF--
<?php if (!function_exists("rockets_SSL_new")) die("skip built without TLS"); ?>
--FILE--
<?php
require __DIR__ . "/helpers.inc";
function attempt(string $title, int $sctx, int $cctx, string $host = 'localhost'): void {
    [$server, $client] = tls_pair($sctx, $cctx);
    $result = handshake($server, $client, $host);
    if ($result === 'ok') {
        // In TLS 1.3 the client is ready before the server has checked its certificate.
        rockets_SSL_write($server, 'welcome');
        $result = read_wait($client);
    }
    echo "$title: $result\n";
    // Nothing goes through a connection that has been refused.
    if (rockets_SSL_get_error($client) === ROCKETS_SSL_ERROR_SSL && rockets_SSL_write($client, 'secret') !== -1) echo "LEAK\n";
}
$server = server_ctx();
attempt('name', $server, client_ctx());
attempt('IPv4', $server, client_ctx(), '127.0.0.1');
attempt('IPv6', $server, client_ctx(), '::1');
attempt('wrong name', $server, client_ctx(), 'example.test');
attempt('wrong IP', $server, client_ctx(), '127.0.0.2');
attempt('unknown authority', $server, rockets_SSL_CTX_new());
attempt('foreign certificate', server_ctx('foreign'), client_ctx());
$careless = rockets_SSL_CTX_new();
rockets_SSL_CTX_set_verify($careless, ROCKETS_SSL_VERIFY_NONE);
attempt('no check', server_ctx('foreign'), $careless);

echo "\nclients with certificates\n";
$strict = server_ctx();
rockets_SSL_CTX_load_verify_locations($strict, CERTIFICATES . 'ca.crt');
rockets_SSL_CTX_set_verify($strict, ROCKETS_SSL_VERIFY_PEER | ROCKETS_SSL_VERIFY_FAIL_IF_NO_PEER_CERT);
$known = client_ctx();
rockets_SSL_CTX_use_certificate_file($known, CERTIFICATES . 'client.crt');
rockets_SSL_CTX_use_PrivateKey_file($known, CERTIFICATES . 'client.key');
$foreign = client_ctx();
rockets_SSL_CTX_use_certificate_file($foreign, CERTIFICATES . 'foreign.crt');
rockets_SSL_CTX_use_PrivateKey_file($foreign, CERTIFICATES . 'foreign.key');
attempt('known', $strict, $known);
attempt('none', $strict, client_ctx());
attempt('foreign', $strict, $foreign);
?>
--EXPECTF--

name: welcome
IPv4: welcome
IPv6: welcome
wrong name: server: %s alert bad certificate, client: certificate verify failed: hostname mismatch
wrong IP: server: %s alert bad certificate, client: certificate verify failed: IP address mismatch
unknown authority: server: tlsv1 alert unknown ca, client: certificate verify failed: unable to get local issuer certificate
foreign certificate: server: tlsv1 alert unknown ca, client: certificate verify failed: self-signed certificate
no check: welcome

clients with certificates
known: welcome
none: server: peer did not return a certificate, client: ok
foreign: server: certificate verify failed: self-signed certificate, client: ok
