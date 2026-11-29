// The page's small helpers around canvases and files (the LCD is the
// library's paintDotMatrix, sizeCanvas and calcImage library/web/src/canvas.js).

// A PNG Blob of a canvas.
function canvasPng(canvas) {
  return new Promise((resolve) => canvas.toBlob(resolve, "image/png"));
}

// A file or blob for the user to keep (the library's download).
function downloadBytes(name, bytes, type) { calcuDownload(name, bytes, type); }

// A picked/dropped File's bytes.
function fileBytes(file) {
  return file.arrayBuffer().then((b) => new Uint8Array(b));
}
