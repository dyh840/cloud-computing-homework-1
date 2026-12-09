"""Generate three matching tRPC configs from three reachable host:port endpoints."""
import argparse
import ipaddress
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("endpoints", nargs=3, metavar="HOST:PORT")
parser.add_argument("--output", default="conf")
args = parser.parse_args()

for endpoint in args.endpoints:
    host, separator, port = endpoint.rpartition(":")
    if not separator or not 1 <= int(port) <= 65535:
        parser.error(f"invalid endpoint: {endpoint}")
    ipaddress.ip_address(host)

destination = Path(args.output)
destination.mkdir(parents=True, exist_ok=True)
for node, endpoint in enumerate(args.endpoints):
    port = endpoint.rpartition(":")[2]
    clients = "\n".join(
        f"    - name: peer{i}\n"
        f"      target: {target}\n"
        "      protocol: trpc\n"
        "      network: tcp\n"
        "      selector_name: direct"
        for i, target in enumerate(args.endpoints)
    )
    (destination / f"node{node}.yaml").write_text(
        "global:\n"
        "  threadmodel:\n"
        "    fiber:\n"
        "      - instance_name: fiber_instance\n"
        "        concurrency_hint: 4\n"
        "server:\n"
        "  app: mini\n"
        "  server: chord\n"
        f"  admin_port: {int(port) + 1000}\n"
        "  admin_ip: 127.0.0.1\n"
        "  service:\n"
        "    - name: trpc.mini.chord.Chord\n"
        "      protocol: trpc\n"
        "      network: tcp\n"
        "      ip: 0.0.0.0\n"
        f"      port: {port}\n"
        "client:\n"
        "  service:\n"
        f"{clients}\n"
        "plugins:\n"
        "  log:\n"
        "    default:\n"
        "      - name: default\n"
        "        sinks:\n"
        "          local_file:\n"
        f"            filename: node{node}.log\n",
        encoding="utf-8",
    )

