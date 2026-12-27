# Security policy

## Supported versions

There is no released version yet. After the first release, security fixes go into the latest release.

## Reporting a vulnerability

Please report privately, never in a public issue. In this repository, open the "Security and quality" tab and click "Report a vulnerability", or go straight to [the private form](../../security/advisories/new).

Tell us what is affected and how to reproduce it. Add the version label, for example `V1.0 Build 1 (ALEXANDRIA)`, and your Windows version.
Please give us reasonable time to ship a fix before you publish details.

## Verify a download

Every release will come with a `SHA256SUMS.txt` file. Compare the checksum of your download with it:

```
certutil -hashfile "the file you downloaded" SHA256
```

Update packages are signed with the project's key, and the launcher checks the signature before it installs anything. The installer
and the program files are not code-signed yet. We plan to apply to the SignPath Foundation for free code signing when the public
Beta comes out.

By default the launcher looks for updates by itself and downloads them. The README explains what it asks for and how to turn that off.
