"""Executable host tests of native parser/queue/transport code, not Vita tests."""
from pathlib import Path
import http.server
import io
import os
import shlex
import ssl
import subprocess
import tempfile
import threading
import unittest
import zipfile

ROOT = Path(__file__).resolve().parents[1]


class NativeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.work = Path(cls.temp.name)
        cls.exe = cls.work / "native-tests"
        flags = shlex.split(subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", "jansson", "libcurl"], text=True))
        subprocess.run([
            "g++", "-std=c++17", "-O1", "-g", "-Wall", "-Wextra",
            "-fsanitize=address,undefined", "-DHBSTORE_HOST_TEST",
            str(ROOT / "tests/native_harness.cpp"),
            str(ROOT / "native/catalog.cpp"), str(ROOT / "native/jobs.cpp"),
            str(ROOT / "native/transport.cpp"), *flags, "-pthread", "-o", str(cls.exe)
        ], check=True)
        cls.cert, cls.key = cls.work / "test.pem", cls.work / "test.key"
        subprocess.run([
            "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-keyout", str(cls.key), "-out", str(cls.cert), "-days", "1",
            "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost"
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        archive = io.BytesIO()
        with zipfile.ZipFile(archive, "w") as z:
            z.writestr("sce_sys/param.sfo", b"test fixture, not an installable app")
        cls.vpk = archive.getvalue()

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_GET(self):
                if self.path == "/redirect-http":
                    self.send_response(302)
                    self.send_header("Location", "http://localhost/not-allowed")
                    self.end_headers()
                    return
                if self.path == "/missing":
                    self.send_error(404)
                    return
                body = (cls.vpk if self.path == "/valid.vpk" else
                        b"x" * (13 * 1024 * 1024) if self.path == "/oversize" else
                        b"<html>Not a VPK</html>")
                self.send_response(200)
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                try:
                    self.wfile.write(body)
                except (BrokenPipeError, ConnectionResetError, ssl.SSLError):
                    pass

        class Server(http.server.ThreadingHTTPServer):
            def handle_error(self, request, client_address):
                # TLS rejection/aborted writes are expected negative cases.
                pass

        cls.server = Server(("127.0.0.1", 0), Handler)
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(cls.cert, cls.key)
        cls.server.socket = context.wrap_socket(cls.server.socket, server_side=True)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
        cls.port = cls.server.server_port

    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join()
        cls.temp.cleanup()

    def run_harness(self, *args, trusted=True):
        with tempfile.TemporaryDirectory() as cwd:
            env = dict(os.environ, HBSTORE_TEST_CA=str(self.cert if trusted else self.work / "missing-ca.pem"))
            p = subprocess.run([str(self.exe), *args], cwd=cwd, env=env,
                               capture_output=True, text=True, timeout=30)
            self.assertNotIn("AddressSanitizer", p.stderr, p.stderr)
            self.assertNotIn("runtime error:", p.stderr, p.stderr)
            output = Path(cwd) / "ux0:data/HBStore/downloads/0000000000000002.vpk"
            partial = output.with_name(output.name + ".part")
            return p, output.read_bytes() if output.exists() else None, partial.exists()

    def url(self, path, hostname="localhost"):
        return f"https://{hostname}:{self.port}{path}"

    def test_parser_queue_and_heartbeat_behavior(self):
        p, _, _ = self.run_harness("unit")
        self.assertEqual(p.returncode, 0, p.stderr)

    def test_trusted_https_succeeds(self):
        p, _, _ = self.run_harness("fetch", self.url("/valid.vpk"))
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)

    def test_wrong_hostname_is_rejected(self):
        p, _, _ = self.run_harness("fetch", self.url("/valid.vpk", "127.0.0.1"))
        self.assertEqual(p.returncode, 1)

    def test_missing_trust_store_is_rejected(self):
        p, _, _ = self.run_harness("fetch", self.url("/valid.vpk"), trusted=False)
        self.assertEqual(p.returncode, 1)

    def test_https_to_http_redirect_is_rejected(self):
        p, _, _ = self.run_harness("fetch", self.url("/redirect-http"))
        self.assertEqual(p.returncode, 1)

    def test_catalog_size_is_bounded(self):
        p, _, _ = self.run_harness("fetch", self.url("/oversize"))
        self.assertEqual(p.returncode, 1)

    def test_vpk_download_is_finalized(self):
        p, output, partial = self.run_harness("download", self.url("/valid.vpk"))
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        self.assertTrue(p.stdout.startswith("2 "))
        self.assertEqual(output, self.vpk)
        self.assertFalse(partial)

    def test_html_is_not_saved_as_a_vpk(self):
        p, output, partial = self.run_harness("download", self.url("/html"))
        self.assertEqual(p.returncode, 1)
        self.assertIsNone(output)
        self.assertFalse(partial)

    def test_http_error_is_not_reported_as_saved(self):
        p, output, partial = self.run_harness("download", self.url("/missing"))
        self.assertEqual(p.returncode, 1)
        self.assertTrue(p.stdout.startswith("-1 "))
        self.assertIsNone(output)
        self.assertFalse(partial)

    def test_cancelled_download_removes_partial_file(self):
        p, output, partial = self.run_harness("download", self.url("/valid.vpk"), "cancel")
        self.assertEqual(p.returncode, 1)
        self.assertTrue(p.stdout.startswith("-2 "))
        self.assertIsNone(output)
        self.assertFalse(partial)


if __name__ == "__main__":
    unittest.main()
