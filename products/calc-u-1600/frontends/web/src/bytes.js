// The page's small helper that makes bytes of a canvas (the library's
// canvas helpers are library/web/src/canvas.js).

// A PNG Blob of a canvas.
function canvasPng(canvas) {
  return new Promise((resolve) => canvas.toBlob(resolve, "image/png"));
}
