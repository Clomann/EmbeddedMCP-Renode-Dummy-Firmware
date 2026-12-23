"""HTTP keywords for smoke.robot: the Renode image has no HTTP library for Robot."""

import urllib.error
import urllib.request


def http_request(method, url, body=None):
    """Send one request; return "<status> <body>"."""
    data = body.encode() if body is not None else None
    headers = {"Content-Type": "application/json"} if data is not None else {}
    req = urllib.request.Request(url, data=data, method=method, headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=10) as resp:
            return f"{resp.status} {resp.read().decode()}".rstrip()
    except urllib.error.HTTPError as err:
        return f"{err.code} {err.read().decode()}".rstrip()


def upload(url, path, corrupt=False):
    """POST the file at path; with corrupt, one byte in its middle flipped. Return "<status> <body>"."""
    data = bytearray(open(path, "rb").read())
    if corrupt:
        data[len(data) // 2] ^= 0xFF
    req = urllib.request.Request(url, data=bytes(data), method="POST")
    with urllib.request.urlopen(req, timeout=300) as resp:
        return f"{resp.status} {resp.read().decode()}".rstrip()
