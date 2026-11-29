// The page's small helpers that make bytes of a canvas or a file (the
// library's canvas helpers are library/web/src/canvas.js).

// A PNG Blob of a canvas.
function canvasPng(canvas) {
  return new Promise((resolve) => canvas.toBlob(resolve, "image/png"));
}

// A picked/dropped File's bytes.
function fileBytes(file) {
  return file.arrayBuffer().then((b) => new Uint8Array(b));
}
