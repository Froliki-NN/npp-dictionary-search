# Release and Plugins Admin submission

Repository: https://github.com/Froliki-NN/npp-dictionary-search
Owner: Froliki-NN. Windows runtime verification, release and upstream submission
are still pending. This checklist records the remaining publication procedure.

## Before submitting

1. Connect the intended GitHub account and select the repository owner.
2. Push this source tree (not build intermediates or private dictionaries) and run
   the supplied workflow. Confirm green x86 and x64 build/core/example/resource/DLL
   tests; download the exact artifacts to be released.
3. Complete the real Notepad++ integration checks in WINDOWS_CHECKS.md, including
   the oldest version you plan to declare supported. CI DLL-loading is not a test
   of Notepad++ docking, themes or Plugins Admin installation.
4. Publish the per-architecture ZIPs, matching source ZIP and SHA256SUMS.txt at a
   versioned GitHub release tag v0.2.0. If using different build outputs, regenerate
   packages and hashes. Never replace already-published ZIP bytes under the same tag.
5. Run tools/catalog_entry.py with the real OWNER/REPO, author and tested minimum
   version. This generates exact per-architecture JSON entries; it does not publish.
6. Fork https://github.com/notepad-plus-plus/nppPluginList and insert the entries into
   src/pl.x64.json and src/pl.x86.json. Check for an existing DictionarySearch name.
7. Test install, update and removal with the debug Plugins Admin procedure in the
   official documentation. Verify the hashes against the actual downloaded ZIPs.
8. Submit a PR changing only those two JSON files. Use CATALOG_PR.md as the draft
   body only after replacing its pending test status with measured results.

Example local metadata command (OWNER/REPO and AUTHOR must be real):

```sh
python tools/catalog_entry.py --repo OWNER/REPO --author AUTHOR --npp-min 8.6.5
```

The minimum above is a target, not a verified compatibility declaration. Choose
the oldest version that passed the Windows checks. Repository creation and release
publication can be performed with GitHub CLI after authorization; no credentials
belong in source files, archives, issues or chat.

The list is maintained separately from the plugin repository. Uploading a GitHub
release does not itself list the plugin. Review/acceptance is controlled by the
Notepad++ maintainers and has no guaranteed completion date.

Official instructions:
https://github.com/notepad-plus-plus/npp-usermanual/blob/master/content/docs/plugins.md#plugin-list
https://github.com/notepad-plus-plus/nppPluginList
