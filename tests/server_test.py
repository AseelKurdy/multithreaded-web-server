"""End-to-end checks: start the server with each policy and send it real requests.

Usage: make test
"""
import socket
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor

HOST, PORT = "localhost", 8321


def request(method, path, port, timeout=10):
    with socket.create_connection((HOST, port), timeout=timeout) as s:
        s.sendall(f"{method} {path} HTTP/1.1\r\nhost: test\r\n\r\n".encode())
        data = b""
        try:
            while chunk := s.recv(4096):
                data += chunk
        except ConnectionResetError:
            pass
    return data.decode(errors="replace")


def start(port, threads, queue, policy):
    server = subprocess.Popen(["build/server", str(port), str(threads), str(queue), policy],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(0.5)
    assert server.poll() is None, "server did not start"
    return server


def check(name, ok):
    print(("PASS " if ok else "FAIL ") + name)
    return ok


def main():
    results = []
    for i, policy in enumerate(["block", "dt", "dh", "bf", "random"]):
        port = PORT + i
        server = start(port, 4, 16, policy)
        try:
            results.append(check(f"{policy}: static file", "200 OK" in request("GET", "/home.html", port)))
            results.append(check(f"{policy}: missing file is 404", "404" in request("GET", "/nope.html", port)))
            results.append(check(f"{policy}: CGI program", "200 OK" in request("GET", "/output.cgi?0.1", port)))
            results.append(check(f"{policy}: VIP request", "200 OK" in request("REAL", "/home.html", port)))
        finally:
            server.kill()
            server.wait()

    port = PORT + 10
    server = start(port, 4, 16, "block")
    try:
        begin = time.time()
        with ThreadPoolExecutor(4) as pool:
            replies = list(pool.map(lambda _: request("GET", "/output.cgi?1", port), range(4)))
        elapsed = time.time() - begin
        results.append(check(f"4 one-second requests run in parallel ({elapsed:.1f}s)",
                             all("200 OK" in r for r in replies) and elapsed < 3))
        with ThreadPoolExecutor(12) as pool:
            replies = list(pool.map(lambda _: request("GET", "/home.html", port), range(100)))
        results.append(check("100 concurrent requests all answered", all("200 OK" in r for r in replies)))
    finally:
        server.kill()
        server.wait()

    raise SystemExit(0 if all(results) else 1)


if __name__ == "__main__":
    main()
