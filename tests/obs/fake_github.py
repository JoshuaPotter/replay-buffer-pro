"""Stands in for GitHub, so the plugin can update itself to a release that isn't published yet.

OBS is started with HTTPS_PROXY set to this server, which answers for the three GitHub hosts the plugin
talks to and refuses every other one. The plugin is not changed for this: it checks the certificate as
usual, against a throwaway authority that is trusted on this machine only while the test runs.
"""

import datetime
import hashlib
import json
import socketserver
import ssl
import tempfile
import threading
from contextlib import contextmanager
from dataclasses import dataclass, field
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.x509.oid import ExtendedKeyUsageOID, NameOID

import machine

REPOSITORY = "JoshuaPotter/replay-buffer-pro"
API, RAW, DOWNLOADS = "api.github.com", "raw.githubusercontent.com", "github.com"
STORAGE = "release-assets.githubusercontent.com"  # Where GitHub sends release downloads on to
STORED = "/github-production-release-asset/1"
HOSTS = (API, RAW, DOWNLOADS, STORAGE)
ROOT_NAME = "Replay Buffer Pro test"
CHANGE = "A change only this test knows about."


@dataclass
class Release:
    version: str
    package: bytes
    sources: Path  # A checkout of the repository, for the files the plugin reads at the release's tag
    sha256: str = ""
    stall: threading.Event = field(default_factory=threading.Event)  # Set to hold the download halfway

    @property
    def file_name(self):
        return f"replay-buffer-pro-{self.version}{machine.PACKAGE_SUFFIX}"

    def answer(self, host, path):
        """Status, extra header and body for a request, in the form GitHub gives them"""
        if host == API and path == f"/repos/{REPOSITORY}/releases/latest":
            digest = self.sha256 or hashlib.sha256(self.package).hexdigest()
            return 200, "", json.dumps({"tag_name": self.version, "assets": [{
                "name": self.file_name,
                "browser_download_url": f"https://{DOWNLOADS}/{REPOSITORY}/releases/download/{self.version}/{self.file_name}",
                "size": len(self.package),
                "digest": f"sha256:{digest}",
            }]}).encode()
        if host == RAW and path == f"/{REPOSITORY}/{self.version}/buildspec.json":
            return 200, "", (self.sources / "buildspec.json").read_bytes()
        if host == RAW and path == f"/{REPOSITORY}/{self.version}/site/src/content/changelog.md":
            changelog = (self.sources / "site/src/content/changelog.md").read_text(encoding="utf-8")
            introduction, separator, entries = changelog.partition("\n## ")
            entry = f"\n## {self.version} (2026-01-02)\n\nTest release.\n\n- **Test.** {CHANGE}\n"
            return 200, "", (introduction + entry + separator + entries).encode()
        if host == DOWNLOADS and path == f"/{REPOSITORY}/releases/download/{self.version}/{self.file_name}":
            return 302, f"Location: https://{STORAGE}{STORED}\r\n", b""
        if host == STORAGE and path == STORED:
            return 200, "", self.package
        return 404, "", b""


def certificates(folder, revocation_url):
    """A root certificate and one it signed for GitHub's hosts, with the revocation list Windows asks for"""
    now = datetime.datetime.now(datetime.timezone.utc)
    lifetime = datetime.timedelta(days=1)
    root_key, key = ec.generate_private_key(ec.SECP256R1()), ec.generate_private_key(ec.SECP256R1())
    root_name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, ROOT_NAME)])

    def certificate(name, public_key):
        return (x509.CertificateBuilder().subject_name(name).issuer_name(root_name).public_key(public_key)
                .serial_number(x509.random_serial_number())
                .not_valid_before(now - lifetime).not_valid_after(now + lifetime))

    root = (certificate(root_name, root_key.public_key())
            .add_extension(x509.BasicConstraints(ca=True, path_length=0), critical=True)
            .add_extension(x509.SubjectKeyIdentifier.from_public_key(root_key.public_key()), critical=False)
            .sign(root_key, hashes.SHA256()))
    leaf = (certificate(x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, API)]), key.public_key())
            .add_extension(x509.SubjectAlternativeName([x509.DNSName(host) for host in HOSTS]), critical=False)
            .add_extension(x509.ExtendedKeyUsage([ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
            .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(root_key.public_key()), critical=False)
            .add_extension(x509.CRLDistributionPoints([x509.DistributionPoint(
                [x509.UniformResourceIdentifier(revocation_url)], None, None, None)]), critical=False)
            .sign(root_key, hashes.SHA256()))
    revoked = (x509.CertificateRevocationListBuilder().issuer_name(root_name)
               .last_update(now - lifetime).next_update(now + lifetime)
               .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(root_key.public_key()), critical=False)
               .add_extension(x509.CRLNumber(1), critical=False)
               .sign(root_key, hashes.SHA256()))

    root_file, leaf_file = folder / "root.crt", folder / "github.pem"
    root_file.write_bytes(root.public_bytes(serialization.Encoding.PEM))
    leaf_file.write_bytes(leaf.public_bytes(serialization.Encoding.PEM) + key.private_bytes(
        serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
    return root_file, leaf_file, revoked.public_bytes(serialization.Encoding.DER)


class Handler(socketserver.BaseRequestHandler):
    def read_request(self, connection):
        received = b""
        while b"\r\n\r\n" not in received:
            more = connection.recv(4096)
            if not more:
                return None, None
            received += more
        method, target, _ = received.split(b"\r\n", 1)[0].decode().split(" ")
        return method, target

    def reply(self, connection, status, header, body):
        connection.sendall(f"HTTP/1.1 {status} Test\r\nContent-Length: {len(body)}\r\n{header}"
                           "Connection: close\r\n\r\n".encode())
        half = len(body) // 2
        connection.sendall(body[:half])
        release = self.server.release
        while body is release.package and release.stall.is_set():
            if self.server.stopping.wait(0.1):
                return
        connection.sendall(body[half:])

    def handle(self):
        try:
            method, target = self.read_request(self.request)
            if method == "GET":  # Windows fetching the revocation list
                self.reply(self.request, 200, "", self.server.revoked)
            elif method == "CONNECT":
                host = target.rsplit(":", 1)[0]
                if host not in HOSTS:  # OBS's own services
                    self.reply(self.request, 403, "", b"")
                    return
                self.request.sendall(b"HTTP/1.1 200 Connected\r\n\r\n")
                with self.server.tls.wrap_socket(self.request, server_side=True) as connection:
                    _, path = self.read_request(connection)
                    if path:
                        answer = self.server.release.answer(host, path)
                        self.server.seen.append(f"{answer[0]} {host}{path}")
                        self.reply(connection, *answer)
        except OSError as error:  # The plugin hangs up when an update is cancelled
            self.server.seen.append(f"{type(error).__name__}: {error}")


class Server(socketserver.ThreadingTCPServer):
    daemon_threads = True

    def __init__(self, release):
        super().__init__(("127.0.0.1", 0), Handler)
        self.release = release
        self.stopping = threading.Event()
        self.seen = []
        self.url = f"http://127.0.0.1:{self.server_address[1]}"
        self.environment = dict.fromkeys(machine.PROXY_VARIABLES, self.url)


@contextmanager
def serve(release):
    with tempfile.TemporaryDirectory() as folder, Server(release) as server:
        root, leaf, server.revoked = certificates(Path(folder), f"{server.url}/revoked.crl")
        server.tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        server.tls.load_cert_chain(leaf)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        machine.trust(root)
        try:
            yield server
        finally:
            machine.distrust(ROOT_NAME)
            server.stopping.set()
            server.shutdown()
            print("Requests to the stand-in for GitHub:", *server.seen, sep="\n  ")
