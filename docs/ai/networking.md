# Networking

`fervor::network` sends messages between one server and many clients. The same
code works for dedicated servers, for players who host a game, and for playing
alone, because the kind of connection only depends on an address.

| Address | Used for | Listen | Connect |
| --- | --- | --- | --- |
| `memory://name` | The player who hosts, playing alone, tests | Everywhere | Everywhere |
| `udp://host:port` | Dedicated servers, local networks | Desktop | Desktop |
| `ws://host:port/path` | Browsers | Desktop | Everywhere |
| `wss://host/path` | Browsers on encrypted pages | No | Web |
| `steam://id:port` | Players who host over Steam | With its library | With its library |

A server can listen at several addresses at once, which is how web and desktop
players play together. Browsers cannot reach players on Steam, so this needs a
dedicated server.

## Layers

1. `include/fervor/network.h` is for games: `Server`, `Client`, events, `Writer`
   and `Reader`.
2. `src/fervor/network/network.cpp` is the protocol that is the same for every
   connection. It handles versions, logins, the limit of players, timeouts, ping,
   the order of unreliable messages, reasons for disconnecting, and simulated bad
   connections.
3. `include/fervor/transport.h` is the interface that moves packets. There is one
   implementation for each kind of address.

## Protocol

The first byte of a packet has its type in the lower four bits and the channel in
the upper ones. Numbers are little-endian.

| Type | Contents | Notes |
| --- | --- | --- |
| Hello | magic number, version, login | First packet of a client |
| Welcome | | The client is accepted |
| Goodbye | reason, text, number of reliable messages in each channel | The sender closes the connection |
| Reliable | message | |
| Unreliable | 16-bit sequence number, message | Older ones are dropped |
| Ping, Pong | time of the sender | Every second, unreliable |

Messages in other channels can arrive after a goodbye. The receiver waits until it
has as many as the goodbye says before it ends the connection.

Clients that do not send a valid hello within the timeout are removed. Everything
from the other side is untrusted: invalid packets end that connection and never
throw. `Reader` returns zeros past the end instead of throwing, so that a game
cannot crash by forgetting to handle an exception.

Transports only collect events while they are updated, and the engine handles
them afterwards. Transports are therefore never called from their own functions.

## Adding a transport

Implement `Transport` and call `registerTransport` with a scheme. Nothing else in
the engine or in games has to change. The interface makes few assumptions, so
that it fits services like Photon or the Nintendo Switch:

- Connections are numbers that the transport chooses. Addresses are only text.
- Games have one host. A service where all players are equal, like a Photon room,
  sends the packets of clients to the player who created the room.
- Unreliable packets can be lost, reordered or sent reliably.
- `close` has to deliver what was sent before, while the other side may still be
  sending. `release` frees a connection that the other side has already ended.
- The transport does not have to report timeouts or reasons for disconnecting.

`testing/network.cpp` runs the same tests for every address in `forEachAddress`,
so a new transport should be added there.

## Implementations

- **UDP** uses ENet 1.3.18 in `src/libraries/enet/libenet`, which is newer than
  the version in LOVE. The changes to it are listed below. Unreliable messages
  have their own ENet channels, because they would wait for lost reliable ones
  otherwise. ENet only supports IPv4 and does not encrypt anything, so
  passwords must not be sent with it.
- **WebSockets** are implemented in `websocket.cpp` with the sockets of ENet, and
  use the browser on the web. They are always reliable, so unreliable messages
  are only dropped while the connection is congested. Servers do not support
  encryption themselves. Pages with `https://` can only use `wss://`, for which
  a reverse proxy has to accept the encrypted connections.
- **Steam** uses `ISteamNetworkingSockets`, which hides the addresses of players
  and gets through routers. Steam can report events in any thread, so they are
  stored until the next update. By default Steam sends at most 256 KB per second
  to each player.

### Limits of UDP

ENet acknowledges packets when they arrive, even if they wait for one that was
lost. It refuses all packets while more than `maximumWaitingData` is waiting,
including the lost one, which would freeze the connection. `Window` in `udp.cpp`
therefore limits how far a sender runs ahead of the oldest packet that was not
acknowledged. The rest waits in a queue, also after closing.

The files of ENet have these changes:

- `peer.c`: Waiting packets count with the memory that they use, and do not count
  anymore when they are dropped.
- `protocol.c`: The time before sending a packet again has a limit. ENet relied on
  it growing to end connections that never acknowledge a packet, so `udp.cpp`
  checks for progress. A peer that is disconnecting answers the other side when
  it disconnects as well.
- `unix.c`, `win32.c`: Datagrams without data, and errors about programs that do
  not listen anymore, do not end receiving.

ENet searches lists of packets for every packet that arrives, which would let one
client use all of the CPU time by sending packets that have to pass many others.
These changes keep the searches short:

- `enet_peer_find_incoming_reliable_command` starts close to the position. For each
  block of 64 sequence numbers, `incomingReliableBlocks` has the last packet.
- `enet_peer_remove_covered_commands` removes packets whose sequence numbers belong to
  a message with fragments. They would stay in the list and block the channel.
- At most 128 unreliable packets can wait in a channel. The ones of `udp.cpp` usually
  do not wait, because ENet only sends a reliable packet in their channels after
  65535 unreliable ones.
- `sentReliableNumbers` has a bit for each packet that was sent, so that
  acknowledgements of others are ignored without a search.

The tests `network.repeatedDatagrams` and `network.overlappingFragments` cover the
first two. Unreliable fragments also need at least one byte each, like reliable
ones, because the memory for tracking them does not count as waiting.

### Browsers

Browsers stop the game loop in tabs that are not visible. The server removes such
players after its timeout.

## Dedicated servers

A program without the window module does not need a display, a GPU or access to
input devices. `Config::tickRate` sets how often it updates, and it sleeps in
between. SIGINT and SIGTERM quit like closing a window. `Config::args` is set in
`conf`, so one program can be both the game and the server, as in
`examples/multiplayer`.

## Sessions

Finding and inviting players is separate from sending messages, because services
differ the most there. `fervor::sessions` has functions to create, list and join
a session, invite a friend, and store a few values that others can see.
`sessions::getAddress` returns an address for `connect`, so the rest of a game
does not depend on the service.

`src/fervor/sessions.cpp` implements this with the lobbies of Steam, where the
address is that of the owner. When the owner leaves, Steam chooses another
player. The game gets a `HostChanged` event, and can start a new server or leave.

Results and events of Steam arrive in `steam::update`, which the main loop calls.
They are stored until the game calls `sessions::poll`. Only one request to create
or join is sent at a time. If the game replaces it, the lobby it entered is left
again before the next request is sent.

`testing/steam` has a library that takes the place of Steam, with which the
`steam_stub` test controls the results and events.

Synchronizing the state of games is also separate. It would use only the public
functions of `Server` and `Client`.
