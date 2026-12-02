"""SDK-independent regression guards; these do not execute the Vita runtime."""
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]


def text(path):
    return (ROOT / path).read_text(encoding="utf-8")


class SourceContracts(unittest.TestCase):
    def test_fork_identity_and_helper_path_agree(self):
        params = {p.attrib["key"]: p.text for p in ET.parse(ROOT / "param.sfx").getroot()}
        self.assertEqual(params["STITLE"], "HB Store")
        self.assertEqual(params["TITLE"], "HB Store (Homebrew Store)")
        self.assertEqual(params["TITLE_ID"], "HBST00001")
        self.assertIn(params["TITLE_ID"], params["CONTENT_ID"])
        self.assertIn(f'ux0:app/{params["TITLE_ID"]}/module/bhbb_dl.suprx', text("src/utils.cpp"))
        self.assertIn("project(HBStore)", text("CMakeLists.txt"))

    def test_tls_fixer_is_required_without_firmware_bypass(self):
        main = text("src/main.cpp")
        self.assertIn('_vshKernelSearchModuleByName("tls_fixer_kernel", &buff)', main)
        self.assertIn("if(tlsFixerID < 0)", main)
        self.assertNotIn('"itlsKernel"', main)
        self.assertNotIn("subVersion", main)
        self.assertLess(main.index("if(tlsFixerID < 0)"), main.index("new Downloader"))

    def test_ssl_pool_is_initialized_before_http(self):
        main = text("src/main.cpp")
        self.assertLess(main.index("sceSslInit(SSL_HEAP_SIZE)"), main.index("sceHttpInit(HTTP_HEAP_SIZE)"))
        self.assertIn("if(sslResult < 0)", main)
        self.assertIn("if(httpResult < 0)", main)

    def test_all_locales_recommend_full_tls_fixer(self):
        for path in (ROOT / "resource/locale").glob("*.xml"):
            strings = {s.attrib["id"]: s.attrib["src"] for s in ET.parse(path).getroot()}
            for key in ("msg_no_itls", "msg_error_ssl"):
                with self.subTest(locale=path.stem, key=key):
                    self.assertIn("tls_fixer", strings[key])
                    self.assertIn("Full", strings[key])

    def test_vitadb_and_cbps_still_have_official_sources(self):
        self.assertIn('"https://www.rinnegatamante.eu/vitadb/list_hbs_json.php"', text("src/db/vitadb.cpp"))
        self.assertIn('"https://raw.githubusercontent.com/KuromeSan/cbps-db/master/cbpsdb.csv"', text("src/db/cbpsdb.cpp"))
        source = text("src/db/source.cpp")
        for label, constructor in (("VITA_DB", "VitaDB"), ("CBPS_DB", "CBPSDB")):
            self.assertRegex(source, rf"case {label}:\s*return .*new {constructor}\(\)")
        settings = ET.parse(ROOT / "resource/file/bhbb_settings.xml")
        active_sources = {item.attrib["title"] for item in settings.iter("list_item")}
        self.assertTrue({"db_name_0", "db_name_1"} <= active_sources)

    def test_no_forced_http_downgrade_remains(self):
        for folder in ("src", "include"):
            for path in (ROOT / folder).rglob("*"):
                if path.suffix in (".cpp", ".h"):
                    self.assertNotIn("HttpsToHttp", path.read_text(encoding="utf-8"), str(path))
        for path in ("src/db/cbpsdb.cpp", "src/db/vhbd.cpp"):
            self.assertIn("Utils::IsValidURLSCE(url.c_str())", text(path))
        self.assertIn("out = downloadURL;", text("src/db/vitadb.cpp"))

    def test_explicit_curl_downloads_verify_certificates(self):
        for path in ("src/utils.cpp", "src/db/vitadb.cpp"):
            source = text(path)
            self.assertIn("CURLOPT_SSL_VERIFYHOST, 2L", source)
            self.assertIn("CURLOPT_SSL_VERIFYPEER, 1L", source)
            self.assertNotIn("CURLOPT_SSL_VERIFYPEER, 0L", source)

    def test_vitadb_checks_file_before_dereferencing(self):
        source = text("src/db/vitadb.cpp")
        self.assertLess(source.index("file.get() == nullptr"), source.index("file.get()->GetFileSize()"))

    def test_empty_vitadb_response_does_not_clear_existing_list(self):
        source = text("src/db/vitadb.cpp")
        self.assertLess(source.index("elemCount == 0"), source.index("pList->Clear()"))

    def test_failed_cbps_download_does_not_advance_cached_commit(self):
        source = text("src/db/cbpsdb.cpp")
        download = source.index("ret = Utils::DownloadFile(CBPSDB_INDEX_URL")
        cache_write = source.index('prevDate = LocalFile::Open(CBPSDB_COMMIT_SHA, SCE_O_WRONLY')
        self.assertIn("if(ret != SCE_OK)\n        return ret;", source[download:cache_write])

    def test_xml_files_are_well_formed(self):
        paths = [ROOT / "param.sfx", * (ROOT / "resource").rglob("*.xml"),
                 ROOT / "sce_sys/livearea/contents/template.xml"]
        for path in paths:
            with self.subTest(path=path.relative_to(ROOT)):
                ET.parse(path)

    def test_original_license_and_credits_preserved(self):
        self.assertIn("GNU GENERAL PUBLIC LICENSE", text("LICENSE"))
        self.assertIn("Copyright (C) 2024 Muhammad Ibrahim", text("src/main.cpp"))
        self.assertIn("### @GrapheneCt", text("README.md"))


if __name__ == "__main__":
    unittest.main()
