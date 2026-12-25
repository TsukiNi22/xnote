# Manual tests

Only what no automated test can prove. Fake data only, on a base made for the test.

| Where | Do | Expected |
| ----- | -- | -------- |
| Windows, real machine | run `xnote-windows-x64-setup.exe` (not signed: *More info*, *Run anyway*), start xnote from the Start menu | the window opens in WebView2 |
| Windows, real machine | update over an installed xnote while it runs | the installer asks to close it, the bases stay |
| Windows, real machine | `xnote serve --lan`, open the address on a phone, pair it | firewall prompt once, the phone reads a page |
| Linux, desktop | open a base without `--window` | native window, the dock shows the xnote icon |
| Phone | scan the pairing QR code with the camera | the code is filled in |
