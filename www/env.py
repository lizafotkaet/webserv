import os

print("Content-Type: text/plain")
print()

for key in (
    "SERVER_PROTOCOL",
    "SERVER_PORT",
    "REMOTE_ADDR",
    "SCRIPT_NAME",
    "PATH_INFO",
    "QUERY_STRING"
):
    print(key + "=" + os.environ.get(key, "<unset>"))