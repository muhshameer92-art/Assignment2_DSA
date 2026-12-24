# Chess club web server

`server.cpp` runs your `clubManager` and lets the page in `web/` use it.
The console program in `Assignment2_DSA/` is separate and still works on its own.

    browser (web/)  --JSON requests-->  server.cpp  --function calls-->  ClubManager.h

## Run it

The server needs a 64-bit build.

**Visual Studio**

1. Open `Assignment2_DSA.slnx` and choose **x64** in the toolbar.
2. Right-click the **ChessServer** project and choose **Set as Startup Project**.
3. Press Ctrl+F5. The first build is slow because the two libraries are large.
4. Open http://127.0.0.1:8080 in your browser.

To go back to the console program, set **Assignment2_DSA** as the startup project.

**g++ on Linux or macOS**

    cd ChessServer
    g++ -std=c++20 server.cpp -o ChessServer -pthread
    ./ChessServer

**g++ on Windows** (a 64-bit MinGW-w64, such as the one from MSYS2)

    cd ChessServer
    g++ -std=c++20 server.cpp -o ChessServer.exe -lws2_32
    .\ChessServer.exe

Press Ctrl+C in the server's window to stop it.

## Good to know

- **Another port:** `ChessServer 9000` uses port 9000.
- **Saved data:** players are kept in `club_data.txt` in the folder the server starts in, and it prints the full path.
  The console program starts in its own folder, so it has its own file. To move your players over, copy the file while both programs are closed.
- **Only this computer** can open the page. Other devices on your network can't.
- **Without the server:** set `USE_SAMPLE_DATA` to `true` in `web/api.js` and open `web/index.html`.
- **Routes:** listed in `web/API.md`. The server adds these errors to that list: `invalid_json` (400),
  `forbidden` (403), `unknown_route` (404), `unsupported_type` (415) and `server_error` (500).

## Test it

With the server built, from the repository folder:

    python tests/server_test.py ChessServer/ChessServer

## Libraries

Both are single files in `third_party/`, under the MIT license.

- [cpp-httplib](https://github.com/yhirose/cpp-httplib) 0.72.0 handles the web connections.
- [JSON for Modern C++](https://github.com/nlohmann/json) 3.12.0 reads and writes JSON.
