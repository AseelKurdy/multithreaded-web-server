<h1 align="center">Multithreaded Web Server</h1>

<p align="center">
  An HTTP server in C with a POSIX thread pool, VIP request priority<br>
  and five strategies for handling overload.
</p>

<p align="center">
  <a href="https://github.com/AseelKurdy/multithreaded-web-server/actions/workflows/ci.yml"><img src="https://github.com/AseelKurdy/multithreaded-web-server/actions/workflows/ci.yml/badge.svg" alt="Build and test status"></a>
  <img src="https://img.shields.io/badge/language-C-informational" alt="C">
  <img src="https://img.shields.io/badge/threads-POSIX-1f6feb" alt="POSIX threads">
  <img src="https://img.shields.io/badge/platform-Linux-FCC624" alt="Linux">
</p>

Pair project in Operating Systems, Technion – Faculty of Computer Science, Winter 2024–25.
**Authors:** Aseel Kurdy · [Yaman](https://github.com/yaman23)

## How it works

```mermaid
flowchart LR
    Client -->|GET or REAL| Main["Main thread<br/>accepts connections"]
    Main -->|GET| Regular["Regular queue"]
    Main -->|REAL| VIP["VIP queue"]
    Regular --> Pool["Worker pool<br/>N threads"]
    VIP --> VipThread["Dedicated<br/>VIP thread"]
    Pool --> Response["Static file<br/>or CGI output"]
    VipThread --> Response
```

- **Thread pool.** Workers are created once at startup and sleep on condition variables until there is work.
- **VIP priority.** `REAL` requests go to a dedicated thread. While one is waiting or running, workers do not start new regular requests.
- **Synchronization.** One mutex protects all the queues, and condition variables signal new work, free space and finished VIP requests.
- **Statistics.** Each response carries headers with its arrival time, its waiting time and the counters of the thread that served it.

### Overload policies

When waiting and running requests together reach the queue size, the chosen policy decides what happens next:

| Policy | Behavior when the server is full |
|---|---|
| `block` | Wait until a place is free |
| `dt` | Drop the new request |
| `dh` | Drop the oldest waiting request and accept the new one |
| `bf` | Wait until the server is empty, then drop the new request |
| `random` | Drop about half of the waiting requests at random and accept the new one |

Under `dt` and `bf`, a new VIP request is still accepted; `dt` makes room by dropping the newest waiting regular request.

## Build and run

Requires Linux (or WSL), `gcc` and `make`. Run the server from the repository root, because it serves files from `public/`.

```bash
make
./build/server 8080 4 16 block
```

The arguments are port, number of workers, queue size and policy. From a second terminal:

```bash
./build/client localhost 8080 home.html GET
./build/client localhost 8080 home.html REAL
./build/client localhost 8080 "output.cgi?2" GET
```

## Tests

```bash
make test
```

[`tests/server_test.py`](tests/server_test.py) starts the server with every policy and checks static files, CGI, 404 and VIP requests, then checks that slow requests run in parallel and that 100 concurrent requests are all answered.

## Repository layout

```
include/   Headers
src/       server.c (threads and policies), queue.c, request.c (HTTP),
           segel.c (system call wrappers), client.c, output.c (CGI program)
public/    Files the server can serve
tests/     End-to-end tests
```

## Credits

The course staff supplied a basic single-threaded server, including the HTTP handling, the client, the CGI program and the `segel` wrappers. The thread pool, queues, synchronization, VIP priority and overload policies are our work.
