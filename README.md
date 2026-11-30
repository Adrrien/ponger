# Ponger

A small C++ game project built with CMake.

## Project structure

- `src/` - source files
- `includes/` - project headers
- `CMakeLists.txt` - build configuration

## Install SFML

This project requires SFML 3.1.0. From the project root, clone SFML and check out its `3.1.0` tag:

```bash
git clone https://github.com/SFML/SFML.git build/SFML-src
cd build/SFML-src
git checkout 3.1.0
cd ../..
```

Configure SFML with CMake GUI or the command line. In CMake GUI, set the source directory to `build/SFML-src`, choose a separate build directory such as `build/SFML-build-old`, and set `CMAKE_INSTALL_PREFIX` to this project's `lib/SFML` directory. Then select **Configure** and **Generate**.

The equivalent command-line steps from the project root are:

```bash
cmake -S build/SFML-src -B build/SFML-build-old \\
	-DCMAKE_INSTALL_PREFIX="$PWD/lib/SFML"
cmake --build build/SFML-build-old --config Release
cmake --install build/SFML-build-old
```

On Windows PowerShell, use a single line or a backtick (`` ` ``) for
continuation; `\` does not continue a command in PowerShell:

```powershell
cmake -S build/SFML-src -B build/SFML-build -DCMAKE_INSTALL_PREFIX="$PWD\lib\SFML"
cmake --build build/SFML-build --config Release
cmake --install build/SFML-build --config Release
```

`cmake --install` runs the install target (equivalent to `make install` with a Makefiles generator) and places SFML's headers, libraries, and CMake package files in `lib/SFML`.

## Build

From the project root:

```bash
cmake -S . -B build/ponger-build -DCMAKE_PREFIX_PATH="$PWD/lib/SFML"
cmake --build build/ponger-build
```

Then run the executable:

```bash
./build/ponger-build/ponger
```

On Windows PowerShell, use:

```powershell
cmake -S . -B build\ponger-build -DCMAKE_PREFIX_PATH="$PWD\lib\SFML"
cmake --build build\ponger-build --config Release
.\build\ponger-build\Release\ponger.exe
```

## Gameplay

Use the left and right arrow keys to position the ball, then hold
**Space** to charge and release it to launch. The green gauge at the top
left shows the current launch power. Two players take turns on the same
keyboard, Red first: Red throws upward from the bottom, Blue downward from the
top. Each side has 10 cups in a 4-3-2-1 triangle facing the opponent's. The ball only scores where it
lands: dose the power so it stops inside an opponent's cup, which is then
removed and earns a point (full power overshoots the table). The turn ends when
the ball stops. The first player to clear all the opponent's cups wins.

## Multiplayer (two computers)

One player hosts (red team), the other joins (blue team) over TCP port 5000:

```bash
./ponger host            # Rouge, waits for the other player
./ponger join <host-ip>  # Bleu
```

Each player can only throw during their own turn. The active player sends the
ball position every frame; when the ball stops, both computers apply the same
result (cup removed, point, next turn). On macOS, port 5000 is used by AirPlay,
so host from Windows/Linux or disable the AirPlay Receiver.

## Compression benchmark

```bash
./build/ponger-build/ponger bench
```

Simulates a server with N moving entities sending snapshots to 4 clients, with
simulated packet loss. Each method adds one technique to the previous one:

| Method | Idea |
|---|---|
| `naive` | id + 3 floats per entity (16 bytes), the reference |
| `quantized+bitpacking` | positions to 1/8 px (14 + 13 bits), angle on 9 bits |
| `+delta` | only entities changed since the last snapshot the client acknowledged; small moves as 8-bit differences |
| `+huffman` | static Huffman code on the bytes of the packet |
| `+filter` | only entities within 300 px of the client |

Packet loss: the server always compresses against the last snapshot the client
**acknowledged**, so a lost packet (or ack) never breaks the client state
(`desyncs` stays 0).

Problem sizes: small / medium / large = 10 / 100 / 1000 entities; a summary at
the end gives the best method per size (bandwidth, speed, robustness).

Altered data: 2 % of the packets get one flipped bit, without then with a CRC32
checksum (a corrupted packet is dropped like a lost one). The client also ignores
impossible values (outside the world). Every send, the state shown by each client
is compared with the real server state (`state_error_px`, `wrong_states_pct`). Results (bandwidth, encode/decode time, quantization error)
are printed and written to `benchmark.csv`. Code: `src/compression/`.

Graphs for the report (needs `pip3 install matplotlib`):

```bash
python3 scripts/plot_benchmark.py build/ponger-build/benchmark.csv graphs
```

Excel table and slides (needs `pip3 install openpyxl python-pptx`):

```bash
python3 scripts/export_excel.py build/ponger-build/benchmark.csv graphs/resultats.xlsx
python3 scripts/make_slides.py graphs graphs/presentation.pptx
```

## Scoreboard

`Scoreboard` (`includes/Scoreboard.hpp`) keeps the score of both teams and draws
it at the top left, along with whose turn it is (or the winner).

## Notes

This project currently includes a minimal setup and can be extended with gameplay logic, assets, and additional modules as development continues.
