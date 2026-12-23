"""HTTP keyword for smoke.robot: the Renode image has no HTTP library for Robot."""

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
