#include "includes.hpp"
#include <csignal>

static volatile std::sig_atomic_t stopRequested = 0;

static void onInterrupt(int)
{
	stopRequested = 1;
}

int main(int argc, char** argv)
{
	// If wrong amount of args, tell user how to use :)
	if (argc > 2) {
		std::cerr << "Usage: ./webserv [configuration file]\n";
		return 1;
	}

	// A closed CGI pipe should fail the write without killing the server.
	if (std::signal(SIGPIPE, SIG_IGN) == SIG_ERR ||
		std::signal(SIGINT, onInterrupt) == SIG_ERR ||
			std::signal(SIGTERM, onInterrupt) == SIG_ERR) { // so when we kill our webserv everything is cleaned up afterwards (like child processes and stuff)
		std::cerr << "Failed to configure signal handlers\n";
		return 1;
	}

	// Use default config file if no path to one is supplied
	const std::string configPath =
		argc == 2 ? argv[1] : "./examples/default/config.conf";

	try {
		// Try to parse the config file into our config class
		WebservConfig config(configPath);
		// Create the web server
		Server server(config.Configs);
		// And.. run it!
		server.run(stopRequested);
	}
	catch (const std::exception& e) {
		// If anything went wrong, print the error
		std::cerr << "Error: " << e.what() << '\n';
		return 1;
	}

	return 0;
}