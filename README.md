CGI BISH

1. method and content length go into environment variables (for the script in the separate process I guesssssss)

2. Right now Server only knows two kinds of fd: listeners and client sockets. CGI adds a third: the two pipe fds of each running script. Each pipe fd has to lead back to the client that owns it.



// command to test timeout

time nc localhost <port>


////////////------ROUTER NOTES-------///////////////////
<h1> URI vs URL vs REQUEST TARGET vs QUERY STRING </h1>


1. every URL is also a URI
2. 