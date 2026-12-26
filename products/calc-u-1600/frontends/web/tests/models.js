// The product's models as the Web tests name them, from models.json (the
// catalogue's): every one in the picker's order, and the groups with their
// models, the default model and the settings' label; and the presets' suffixes in
// the catalogue's order.
const { models } = require('../../../models.json');

const byGroup = {};
for (const m of models) (byGroup[m.group] = byGroup[m.group] || []).push(m);
const groups = Object.values(byGroup).map((group) => {
  const ids = group.map((m) => m.id).sort();
  return {
    ids,
    // The most powerful, the last; a regional version stands for no group.
    standsFor: ids.filter((id) => !group.find((m) => m.id === id).exportModel).pop(),
    label: ids.map((id, i) => (i ? id.slice(id.indexOf('-') + 1) : id)).join(' / '),
  };
}).sort((a, b) => (a.ids[0] < b.ids[0] ? -1 : 1));

module.exports = { groups, ids: groups.flatMap((g) => g.ids), extensions: models.map((m) => `.${m.extension}`) };
