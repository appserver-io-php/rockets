<?php

/**
 * rockets.php
 *
 *
 * NOTICE OF LICENSE
 *
 * This source file is subject to version 3.01 of the PHP license,
 * that is bundled with this package in the file LICENSE, and is
 * available through the world-wide-web at the following url:
 * http://www.php.net/license/3_01.txt
 *
 * If you did not receive a copy of the PHP license and are unable to
 * obtain it through the world-wide-web, please send a note to
 * license@php.net so we can mail you a copy immediately.
 */

/**
 * A php test script show functionality of the extension
 *
 * @copyright  	Copyright (c) 2014 <info@techdivision.com> - TechDivision GmbH
 * @license    	http://www.php.net/license/3_01.txt
 *              PHP License (PHP 3_01)
 * @author      Johann Zelger <jz@appserver.io>
 */

// A web server with 16 threads that all wait for connections on the same socket.
// Needs the extensions sockets, rockets and fhreads. Try it with: curl -i http://127.0.0.1:5556/

const RESPONSE = "HTTP/1.1 200 OK\r\nServer: Rockets/1.0.0\r\nConnection: close\r\nContent-Length: 8\r\n"
    . "Content-Type: text/html;charset=UTF-8\r\n\r\nrockets\n";

$serverFd = rockets_socket(AF_INET, SOCK_STREAM, SOL_TCP);
rockets_setsockopt($serverFd, SOL_SOCKET, SO_REUSEADDR, 1);
rockets_setsockopt($serverFd, SOL_TCP, TCP_NODELAY, 1);
if (rockets_bind($serverFd, '127.0.0.1', 5556) < 0 || rockets_listen($serverFd, 1024) < 0) {
    exit("Port 5556 cannot be used\n");
}

class Acceptor extends Thread
{
    public function __construct(private int $fd)
    {
    }

    public function run(): void
    {
        while (true) {
            $clientFd = rockets_accept($this->fd);
            if ($clientFd < 0) {
                continue;
            }
            rockets_recv($clientFd, 8192);
            rockets_send($clientFd, RESPONSE);
            rockets_close($clientFd);
        }
    }
}

$acceptors = [];
for ($i = 0; $i < 16; $i++) {
    $acceptors[$i] = new Acceptor($serverFd);
    $acceptors[$i]->start();
}
echo "http://127.0.0.1:5556/\n";
