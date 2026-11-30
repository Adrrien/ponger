#include "App.hpp"
#include "Network.hpp"
#include "compression/Benchmark.hpp"
#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "bench")
    {
        runBenchmark();
        return 0;
    }

    Network network;
    if (mode == "host")
    {
        if (!network.host())
            return 1;
    }
    else if (mode == "join")
    {
        if (argc < 3 || !network.join(argv[2]))
        {
            std::cout << "Usage : ponger join <ip>\n";
            return 1;
        }
    }

    App app("Ponger", 1280, 720);
    if (network.isConnected())
        app.setNetwork(&network, mode == "host" ? 0 : 1); // host = Rouge, join = Bleu

    app.run();
    return 0;
}
