# Error box without resumed Activity

External driver stages this fixture, waits for the fresh run marker, launches the
Android HOME intent and verifies Electromux is not the resumed Activity. It then
writes request.json with the same run identifier in this test's userData folder.
The call must return undefined promptly and emit the title/body to Android logs.
This tests a backgrounded Activity, not destroyed-Activity or process recovery.
