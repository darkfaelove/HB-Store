# HB Store device release checklist

**Legacy Sony-SDK implementation only.** The default VitaSDK alpha has its
own [architecture and device checklist](vitasdk-alpha.md). It does not use
the tls_fixer runtime requirement or SceDownload path described below.

Source-contract checks are not a Vita build or a hardware test.
No device results have been recorded for this fork yet.

Initial host-side endpoint probes returned HTTP 200 from both catalog URLs.
CBPS returned 657 CSV rows; VitaDB returned an empty JSON array (`[]`).
The official VitaDB Downloader source uses the same index URL. An alternate
VitaDB domain returned HTML rather than a JSON catalog, so no speculative
endpoint change was made. A nonempty VitaDB catalog remains unverified.
The VitaDB parser now rejects an empty/invalid catalog before clearing its
current list. These host observations do not establish Vita connectivity.

## Prerequisites

- Build `HBStore.vpk` with the Sony SNC SDK and VitaDevelopmentSuite.
- Install current tls_fixer using **Full**, then allow its reboot.
- Do not combine tls_fixer with iTLS-Enso or vitals.
- Record firmware, console model, tls_fixer version, and HB Store commit.
- Use test homebrew and data that may safely be installed or replaced.

## Startup and identity

- Confirm a separate HB Store bubble with title ID `HBST00001`.
- Confirm the original BetterHomebrewBrowser installation is unchanged.
- Without the tls_fixer coordinator, confirm startup shows setup instructions.
- With Full installed, confirm startup reaches the source browser.
- A browser-only coordinator can pass the module-name check: explicitly
  confirm System HTTP and certificates are installed before network testing.
- Check the new TLS setup/error messages in each supported language.
  New translations need native-speaker review.
- Original bitmap artwork and compatibility/cache identifiers remain upstream.

## VitaDB and CBPS

- Select VitaDB, refresh, browse entries, search, sort and open descriptions.
- Load icons and screenshots; resolve both an app URL and its data-file URL.
- Select CBPS and repeat, including forced refresh and a cached reopen.
- Confirm failure responses do not leave partial indexes marked current.
- Exercise a missing or invalid VitaDB download URL without an application crash.

## TLS and background downloads

- Confirm valid HTTPS works and invalid certificates/hostnames fail for both
  explicit curl paths and PafFileExt paths. Verify the bundled curl backend
  trusts the intended CA store; do not work around errors by disabling checks.
- Confirm no application code rewrites an HTTPS URL to HTTP.
- Test redirects and record the final URL scheme.
- Queue a small app download and a data download from each source.
- Suspend/exit HB Store, observe SceShell progress, then verify installed files.
- Record whether each host supports SceShell's native TLS. tls_fixer currently
  excludes SceShell from the modern System HTTP provider, so in-app success
  is not evidence that the queued background task can download.
- Check failed tasks report failure rather than claiming installation succeeded.
- If modern-only hosts fail, a separately scoped foreground downloader or
  supported Shell transport is required before claiming full compatibility.

Do not publish a release as device-validated until these results are recorded.
