# Renderer files inside an ASAR

Pack this directory as app.asar. Run the archive directly with desktop Electron
or include it as assets/app.asar in a fresh Android shell installation.
The test uses BrowserWindow.loadFile and checks the file URL, relative script,
computed style and decoded SVG width. Desktop exits with status zero on success.
Android displays “ASAR renderer passed” after all assertions succeed.
