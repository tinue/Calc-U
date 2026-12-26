// Written by tools/gen_models.py from models.json; do not edit.
// The art of each model and its width / height, known before the session is
// (layout and prerender need it).
const FACE_ART = {
  "PC-1500": "pc1500.webp",
  "PC-1500A": "pc1500A.webp",
  "PC-1500D": "pc1500d.webp",
  "PC-1501": "pc1501.webp",
  "PC-1600": "pc1600.webp",
  "PC-1403H": "pc1403h.webp",
  "PC-1403": "pc1403.webp",
  "PC-1401": "pc1401.webp",
  "PC-1402": "pc1402.webp",
  "PC-1421": "pc1421.webp",
  "PC-1360": "pc1360.webp",
  "PC-1261": "pc1261.webp",
  "PC-1460": "pc1460.webp",
  "PC-1350": "pc1350.webp",
  "PC-1350J": "pc1350jp.webp",
  "PC-1475": "pc1475.webp",
};
const FACE_ASPECT = {
  "PC-1500": 4000 / 1760,
  "PC-1500A": 4000 / 1760,
  "PC-1500D": 4000 / 1760,
  "PC-1501": 4000 / 1760,
  "PC-1600": 4000 / 1777,
  "PC-1403H": 2576 / 1150,
  "PC-1403": 2576 / 1150,
  "PC-1401": 2576 / 1150,
  "PC-1402": 2576 / 1150,
  "PC-1421": 2576 / 1150,
  "PC-1360": 2592 / 1048,
  "PC-1261": 2592 / 1368,
  "PC-1460": 2592 / 1034,
  "PC-1350": 2592 / 1048,
  "PC-1350J": 2592 / 1048,
  "PC-1475": 2592 / 1048,
};
// The models with the function keys F1 to F6.
const FUNCTION_KEY_MODELS = ["PC-1500", "PC-1500A", "PC-1500D", "PC-1501", "PC-1600"];
