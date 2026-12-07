# webserv

НУ ЧЕ НА-НАРОД ПОГНАЛИ НАХУЙ ЕБАНЫЙРООООООООООООТ

Liza's shit


Resources: 

YT vids: https://www.youtube.com/watch?v=9J1nJOivdyw
https://www.youtube.com/watch?v=iInUBOVeBCc&t=684s - wtf is NGINX
https://www.youtube.com/watch?v=2CjQbMGYNIk&t=454s - non-blocking IO (sockets)


A webserver listens on one or more ports (as a rule different processes cannot listen on the same port (linux has exceptions to that?? but nvm)) for a request sent via some transport protocol and returns a response containing the requested resource (a webpage or w/e idek)
- Determining which resource to return is called routing (page/text/image/YT video/etc) - basically connecting the request with the requested resource
    - Static routing: serve files from disk. A request for /images/cat.png gets mapped to a directory you set in the config, and you send the file back (ok sounds ez)
    - Dynamic: CGI. When a request matches a configured extension (like .php or .py), you run that script with fork and execve, pass it the request, and send its output back as the response (ok not so ez)


Http protocol:

> GET / HTTP/1.1
> Host: localhost
> User-Agent: curl/8.5.0
> Accept: */*


TO FIGURE OUT:
???blocking/non-blocking syscalls
???asynchronous programming 
???run a script on my server
???config NGINX
???UNIQUE POINTERS!!!


TODO


inline fc's figure out

start Makefile!!

c++  -Iinclude -Ienum main.cpp src/http/*.cpp -o webserv -std=c++20

We close the client socket not after each event but after the full response has been sent!!! which kinda same in my mind but ok

"Close only when the response is completely written, or on error, timeout, or when recv() returns 0 (client hung up)."

"Send a correct Content-Length and Connection: close, then close after the response is fully flushed. That’s simple and correct. Supporting keep-alive is a nice extra, and it helps with stress testers like siege that reuse connections, but it isn’t required for HTTP/1.0 behavior."


!!! ------------------------ <ON CONFIG:> ----------------------

What it means
When a request comes in, your server joins the root path and the URL path to find the file:

Request	                                File your server should open
GET /	                                ./www/ → with index index.html → ./www/index.html
GET /images/cat.png	                    ./www/images/cat.png
GET /errors/404_not_found.html	        ./www/errors/404_not_found.html
GET /test.py	                        ./www/test.py (run through CGI)


./www is a relative path. It's resolved from the directory where you run ./webserv, not from where the config file lives. If you start the server from the project root, it looks for webserv/www/.

Inheritance: a root set in the server block is the default for every location. A location can override it, like your /upload block with root ./www/uploads;. Watch out with that one: in nginx, root appends the full URI, so /upload/a.txt becomes ./www/uploads/upload/a.txt. nginx's alias directive replaces the matched prefix instead. You can pick either behavior for your server. Just decide which one and implement it consistently.



Parse it: read root into your server config struct, and into each location struct, falling back to the server's value when a location doesn't set one.
Use it: when handling a request, find the matching location, then build path = root + uri. Then stat() that path: if it's a directory, try index or autoindex, and if it doesn't exist, send a 404.
Security: reject URIs containing .. (for example GET /../../etc/passwd). Otherwise people can read files outside www. Evaluators often test this.

!!! there must be a default config file if none is provided

!!! ------------------------ <\ON CONFIG:> ----------------------


1. setting up the connection based on config

AI-generated table to help me keep track of what needs to be parsed in a certain way:
# webserv config directives

| Directive | Where | Repeatable | Value format |
|---|---|---|---|
| `server` | top level | yes | `server { ... }` |
| `location` | server | yes, but each path only once | `location <path> { ... }` |
| `listen` | server | yes | `<port>` or `<ip>:<port>` |
| `server_name` | server | no | `<name> [<name> ...]` |
| `error_page` | server | yes | `<code> [<code> ...] <path>` |
| `client_max_body_size` | server, location | no | `<number>[K\|M\|G]` |
| `root` | server, location | no | `<path>` |
| `index` | server, location | no | `<file>` |
| `autoindex` | server, location | no | `on` \| `off` |
| `allow_methods` | location | no | `<method> [<method> ...]`, from GET, POST, DELETE |
| `return` | location | no | `<code> <url>` |
| `upload_store` | location | no | `<path>` |
| `cgi` | location | yes, but each extension only once | `<.ext> <interpreter path>` |

## Notes

- Directives allowed in both server and location are inherited: a location that doesn't set one takes the server's value.
- The same `listen` value may appear in different server blocks (virtual hosting, separated by `server_name`), but not twice in one server.
- The first server for a given host:port is the default for that address.
- `error_page` codes should be 300–599; `return` codes should be 3xx.
- `listen` without an IP binds to `0.0.0.0`. Port must be 1–65535.
- Duplicate non-repeatable directives in the same block are a config error.

## Notation

- `<name>`: placeholder for a value
- `[ ... ]`: optional part
- `...`: the previous item can repeat
- `a | b`: one of the listed options

## Notable decisions
- Strings can have newline literals
- Spaces (space/tab/newline) are "just" whitespace except when they separate words (eg "listen 80" needs a space)
- Dumb shit like "listen 80\n\n;" is valid, the semicolon is on another line but still closes the directive fine
- Simple directives (non-block) always MUST close with ;


Below is yet another AI generated table of headers that webserv needs to support and how to store them.
This is useful for me during HTTP parsing mostly
# Request headers

Every header is stored in a generic map: names lowercased, repeated values comma-joined. CGI receives all of them as `HTTP_*` environment variables. The headers below are the ones webserv actively acts on.

| Header | Why webserv needs it | If it appears twice | How to store it |
|---|---|---|---|
| `Host` | Required in HTTP/1.1 (400 if missing). It picks the server block via `server_name` | Reject with **400** | Hostname lowercased, with the port split off and stored separately. The raw value is still kept for CGI |
| `Content-Length` | Tells you where the body ends. Also checked against `client_max_body_size` (413 if too big) | Reject with **400** | Unsigned integer. Digits only, and check for overflow. Anything else is a 400 |
| `Transfer-Encoding` | Chunked request bodies, which the subject requires you to unchunk before passing them to CGI | Comma-join | In practice a single "is chunked" flag. If the last coding isn't `chunked`, reject. Unsupported codings get a **501** |
| `Content-Type` | Passed to CGI as `CONTENT_TYPE`. Uploads need its `boundary` parameter to split a `multipart/form-data` body | Reject with **400** | String. Parse out the media type and parameters (like `boundary`) when you need them |

### Rules across headers

- **`Content-Length` and `Transfer-Encoding` both present:** reject with 400.
- **Body expected but neither header present:** 411 Length Required.
- **Header names:** compare them case-insensitively. Lowercase them on insert so lookups are simple.
- **`Expect: 100-continue`** is optional. If you ignore it, curl waits about a second and then sends the body anyway. If you want, you can reply with `100 Continue` first.
