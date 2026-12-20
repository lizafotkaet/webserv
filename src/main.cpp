#include "includes.h"
#include "http/HttpParser.hpp"
#include "config/WebservConfig.hpp"
#include <iostream>
#include <string>
#include <vector>

#include <algorithm>
#include <fstream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#include <filesystem>

// AI-assisted function for early testing, takes path to file and a parser
// reads it and splits it up into a random amount of pieces to simulate how
// the data would come in parts from our event loop thing
// each piece gets fed into the parser, which continuously tries to parse
// until it's either invalid or finished
bool FeedFileInRandomParts(HttpParser& parser, const std::string& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file) {
		//std::cout << "No such request file\r\n";
		return false;
	}
	std::ostringstream stream;
	stream << file.rdbuf();
	std::string data = stream.str();
	if (data.empty()) {
		//std::cout << "Request file is empty\r\n";
		return false;
	}

	std::mt19937 rng{std::random_device{}()};
	std::size_t partCount = std::uniform_int_distribution<std::size_t>(1, data.size())(rng);

	std::vector<std::size_t> cuts(data.size() - 1);
	std::iota(cuts.begin(), cuts.end(), 1);
	std::shuffle(cuts.begin(), cuts.end(), rng);
	cuts.resize(partCount - 1);
	std::sort(cuts.begin(), cuts.end());
	cuts.push_back(data.size());

	std::size_t start = 0;
	for (std::size_t cut : cuts) {
		if (parser.resultState == HttpParserResultState::INVALID) {
			//std::cout << "Invalid request\r\n";
			return false;
		}
		data.substr(start, cut - start);
		std::string_view part(data.begin() + start, data.begin() + cut);
		parser.AppendBytes(part);
		start = cut;
	}
	return true;
}

// AI-assisted as well, temporary, just no time to write my own tests really
void HttpParseTesting(std::vector<std::string> args) {
    if (args.size() != 1) {
        std::cout << "Wrong amount of args\r\n";
        return;
    }

    std::filesystem::path path(args[0]);
    std::error_code ec;

    auto runOne = [](const std::string& file, const std::string& filename) {
        HttpParser parser;
		bool feedRes = FeedFileInRandomParts(parser, file);
		bool success = (int)parser.resultState == 1;
		if (feedRes && success) {
			if (filename.starts_with("ok")) std::cout << "✅ " << filename << "(" << (int)parser.parsingStatusCode << ")\r\n";
			else std::cout << "⛔ " << filename << "(" << (int)parser.parsingStatusCode << ")\r\n";
		}
		else {
			if (filename.starts_with("ok")) std::cout << "⛔ " << filename << "(" << (int)parser.parsingStatusCode << ")\r\n";
			else std::cout << "✅ " << filename << "(" << (int)parser.parsingStatusCode << ")\r\n";
		}
    };

    if (std::filesystem::is_directory(path, ec)) {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(path, ec)) {
            if (entry.is_regular_file())
                files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());

        for (const auto& file : files) {
            runOne(file.string(), file.filename().string());
        }
    } else {
        runOne(args[0], std::filesystem::path(args[0]).filename().string());
    }
}

void ConfigParseTesting(std::vector<std::string> args) {
	if (args.size() != 1) {
		std::cout << "Wrong args";
		return;
	}
	WebservConfig config(args[0]);
}

// Temporary until the config parser is hooked up: swap this for WebservConfig(path).Configs


//  NEXT STEP: GET THIS ONE TO WORKKKKKKKKK (at least a)
static std::vector<ServerConfig> makeTestConfig()
{
	// ServerConfig a;
	// a.Listens = { {"0.0.0.0", 8080}, {"127.0.0.1", 8081} };
	// a.ServerNames = { "localhost" };
	// a.ClientMaxBodySize = 1024 * 1024;
	// a.Root = "./www";
	// a.Index = "index.html";
	// a.ErrorPages[404] = "/errors/404.html";
	// LocationConfig root;
	// root.Path = "/";
	// root.AllowedMethods = {"GET", "POST"};
	// root.CgiHandlers[".py"] = "/usr/bin/python3";
	// a.Locations = {root};

	// LocationConfig redirect;
	// redirect.Path = "/redirect";
	// redirect.Redirect = std::make_pair(302, std::string("/"));
	// a.Locations.push_back(redirect);

	// LocationConfig files;
	// files.Path = "/files";
	// files.Autoindex = true;
	// a.Locations.push_back(files);

	// LocationConfig uploads;
	// uploads.Path = "/uploads";
	// uploads.AllowedMethods = { "GET", "POST", "DELETE" };
	// uploads.UploadStore = "./www/uploads";
	// uploads.Autoindex = true;
	// a.Locations.push_back(uploads);

	// ServerConfig b;
	// b.Listens = { {"0.0.0.0", 9090} };
	// b.ClientMaxBodySize = 1024 * 1024;
	// b.Root = "./www2";
	// b.Index = "index.html";

	// ServerConfig c; // an extra config so we have 2 ports on the same port but is okkkk we always pick the b one
	// c.Listens = { {"0.0.0.0", 9090}, {"0.0.0.0", 9090}};
	// c.ServerNames = {"other"};
	// c.ClientMaxBodySize = 1024 * 1024;
	// c.Root = "./www3";
	// c.Index = "index.html";
	ServerConfig e;
	e.Listens = { {"0.0.0.0", 8080} };
	e.ServerNames = { "localhost" };
	e.ClientMaxBodySize = 200 * 1024 * 1024;
	e.Root = "./www";
	e.Index = "index.html";

	// / : GET only
	LocationConfig root_e;
	root_e.Path = "/";
	root_e.AllowedMethods = {"GET"};
	e.Locations = {root_e};
	
	// LocationConfig bla;
	// bla.Path = "/";
	// bla.AllowedMethods = {"POST"};
	// // bla.CgiHandlers[".bla"] = "./cgi_tester";
	// e.Locations.push_back(bla);

	// /post_body : POST only, max body size 100
	LocationConfig postBody;
	postBody.Path = "/post_body";
	postBody.AllowedMethods = {"POST"};
	postBody.ClientMaxBodySize = 100;
	postBody.UploadStore = "./www/uploads";
	e.Locations.push_back(postBody);

	// /directory/ : GET only, root is YoupiBanane
	LocationConfig directory;
	directory.Path = "/directory/";
	directory.AllowedMethods = {"GET", "POST"};
	directory.CgiHandlers[".bla"] = "./cgi_tester";
	directory.Root = "./YoupiBanane";
	directory.Index = "youpi.bad_extension";
	e.Locations.push_back(directory);

	


	return { e};
}


// ai generated test:
// ./webserv router   (run from the repo root, it uses the real ./www folder)
// Builds a config by hand, throws fake requests at Router::route and checks the result.
void RouterTesting(std::vector<std::string> args)
{
	(void)args;

	ServerConfig server;
	server.Root = "./www";
	server.Index = "index.html";
	server.ClientMaxBodySize = 1024 * 1024;

	LocationConfig root;
	root.Path = "/";
	root.AllowedMethods = { "GET" };
	root.CgiHandlers[".py"] = "/usr/bin/python3";

	LocationConfig old;
	old.Path = "/old";
	old.Redirect = std::make_pair(301, std::string("/new"));

	LocationConfig files;
	files.Path = "/files";
	files.AllowedMethods = { "GET" };
	files.Autoindex = true;

	LocationConfig upload;
	upload.Path = "/upload";
	upload.AllowedMethods = { "POST", "DELETE" };
	upload.UploadStore = "./www/uploads";
	upload.ClientMaxBodySize = 10;

	LocationConfig kapouet;   // location with its own root: prefix gets stripped
	kapouet.Path = "/kapouet";
	kapouet.Root = "./www/files";

	LocationConfig cgiPost;
	cgiPost.Path = "/cgi-bin";
	cgiPost.AllowedMethods = { "POST", "DELETE" };
	cgiPost.CgiHandlers[".py"] = "/usr/bin/python3";

	LocationConfig scripts;   // same folder as /cgi-bin, but falls under "GET" only
	scripts.Path = "/scripts";
	scripts.Root = "./www/cgi-bin";
	scripts.AllowedMethods = { "GET" };
	scripts.CgiHandlers[".py"] = "/usr/bin/python3";

	server.Locations = { root, old, files, upload, kapouet, cgiPost, scripts };

	static const char* names[] = { "StaticFile", "Autoindex", "Redirect", "Upload", "Delete", "Cgi", "Error" };

	struct Test {
		HttpMethod  method;
		std::string path;
		std::string body;
		RouteAction expectAction;
		int         expectCode;
	};
	std::vector<Test> tests = {
		{ HttpMethod::GET,    "/",                       "", RouteAction::StaticFile, 200 },
		{ HttpMethod::HEAD,   "/index.html",             "", RouteAction::StaticFile, 200 },
		{ HttpMethod::GET,    "/nope.html",              "", RouteAction::Error,      404 },
		{ HttpMethod::GET,    "/old/whatever",           "", RouteAction::Redirect,   301 },
		{ HttpMethod::GET,    "/files",                  "", RouteAction::Redirect,   301 },
		{ HttpMethod::GET,    "/files/",                 "", RouteAction::Autoindex,  200 },
		{ HttpMethod::GET,    "/files/hello.txt",        "", RouteAction::StaticFile, 200 },
		{ HttpMethod::GET,    "/kapouet/hello.txt",      "", RouteAction::StaticFile, 200 },
		{ HttpMethod::POST,   "/files/hello.txt",        "", RouteAction::Error,      405 },
		{ HttpMethod::DELETE, "/",                       "", RouteAction::Error,      405 },
		{ HttpMethod::POST,   "/upload",                 "small", RouteAction::Upload, 200 },
		{ HttpMethod::POST,   "/upload",                 "way too big body", RouteAction::Error, 413 },
		{ HttpMethod::DELETE, "/upload/doesnotexist",    "", RouteAction::Error,      404 },
		{ HttpMethod::GET,    "/uploads",                "", RouteAction::Redirect,   301 }, // "/uploads" is NOT "/upload"
		{ HttpMethod::GET,    "/../../etc/passwd",       "", RouteAction::Error,      400 },
		{ HttpMethod::GET,    "/files/%2e%2e/index.html","", RouteAction::StaticFile, 200 },
		{ HttpMethod::GET,    "/scripts/hello.py",       "", RouteAction::Cgi,        200 },
		{ HttpMethod::HEAD,   "/scripts/hello.py",       "", RouteAction::Cgi,        200 },
		{ HttpMethod::POST,   "/cgi-bin/hello.py",       "hi", RouteAction::Cgi,      200 },
		{ HttpMethod::DELETE, "/cgi-bin/hello.py",       "", RouteAction::Delete,     200 }, // router only decides, nothing is deleted
		{ HttpMethod::POST,   "/scripts/hello.py",       "", RouteAction::Error,      405 },
		{ HttpMethod::GET,    "/nope.py",                "", RouteAction::Error,      404 },
		{ HttpMethod::GET,    "/%zz",                    "", RouteAction::Error,      400 },
	};

	int failed = 0;
	for (const Test& t : tests) {
		HttpRequest req;
		req.Method = t.method;
		req.Path = t.path;
		req.Body = t.body;

		RouteResult r = Router::route(req, server);
		bool ok = r.action == t.expectAction && r.statusCode == t.expectCode;
		if (!ok)
			failed++;

		std::cout << (ok ? "✅ " : "⛔ ") << t.path
		          << "  ->  " << names[static_cast<int>(r.action)] << " " << r.statusCode
		          << "  fs=" << r.fsPath;
		if (!r.redirectTarget.empty()) std::cout << "  location=" << r.redirectTarget;
		if (!r.allowHeader.empty())    std::cout << "  allow=" << r.allowHeader;
		if (!ok)
			std::cout << "   (expected " << names[static_cast<int>(t.expectAction)] << " " << t.expectCode << ")";
		std::cout << "\n";
	}
	std::cout << (tests.size() - failed) << "/" << tests.size() << " passed\n";
}

/*
	this shit for signals to deal with later!!!
*/
static Server* g_server = nullptr;

static void onSignal(int)
{
	if (g_server)
		g_server->stop();
}

// Starts the real server: ./webserv server  then hit it with curl / nc
int ServerTesting(std::vector<std::string> args)
{
	(void)args;
	std::signal(SIGINT, onSignal);
	std::signal(SIGPIPE, SIG_IGN);   // a client closing mid-send must not kill us

	try {
		std::vector<ServerConfig> configs = makeTestConfig();
		Server server(configs);
		g_server = &server;
		server.run();
		g_server = nullptr;
	} catch (const std::exception& e) {
		std::cerr << "Error: " << e.what() << std::endl;
		return 1;
	}
	return 0;
}

int main(int argc, char** argv) {
	if (argc < 2) {
		std::cout << "Need at least one argument. First argument is the name of whatever \
		you wanna test, the rest is... whatever arguments your test takes" << std::endl;
		return 1;
	}
	std::string testName = argv[1];
	std::vector<std::string> args(argv + std::min(argc, 2), argv + argc);

	if (testName == "http_parse") HttpParseTesting(args);
	else if (testName == "config_parse") ConfigParseTesting(args);
	else if (testName == "server") return ServerTesting(args);
	else if (testName == "router") RouterTesting(args);
	// Add more "else if" statements here with different names and function calls to test your own stuff :)
	// "args" will hold any arguments beyond the name, so pass those if you need 'em
	// eg: ./webserv config_parse path/to/config/config.txt
	else std::cout << "No test \""  << testName << "\" found" << std::endl;
}
