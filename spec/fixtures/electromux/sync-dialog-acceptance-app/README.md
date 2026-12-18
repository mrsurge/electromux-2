# Physical synchronous dialog acceptance

Stage only when the user is ready. Ten sequential prompts check message buttons
and Android Back, open single/multiple/directory selections, parentless open/save
cancellation, save path return, and overwrite confirmation. Each dialog title
specifies the action. No taps or native results are injected.

The fixture creates a unique seed directory in its own userData test directory.
It proves that save returns a path without creating/overwriting a file itself;
Node performs the explicit new-file write only after the call returns.
`progress.json` and `result.json` contain the phase and actual assertions. They
must be inspected; seeing a dialog alone is not acceptance. Configuration changes
while sync UI is open are a separate test.

Path assertions resolve filesystem aliases; a new save target resolves its parent
and preserves the filename. Array/string return types and cancellation stay strict.
