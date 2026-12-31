// Presentation helpers for flash.html. No serial, firmware or build state lives here.
export function revealDetails(detail) {
  for (let current = detail; current; current = current.parentElement?.closest('details')) current.open = true;
}

const helps = [...document.querySelectorAll('.flash-help')];
function setHelp(item, visible) {
  item.querySelector('.flash-tooltip').hidden = !visible;
  item.querySelector('.flash-help-button').setAttribute('aria-expanded', String(visible));
}
for (const item of helps) {
  const button = item.querySelector('.flash-help-button');
  const show = () => helps.forEach(other => setHelp(other, other === item));
  item.addEventListener('mouseenter', show);
  item.addEventListener('mouseleave', () => {
    if (!item.contains(document.activeElement)) setHelp(item, false);
  });
  button.addEventListener('focus', show);
  button.addEventListener('click', show);
  item.addEventListener('focusout', event => {
    if (!item.contains(event.relatedTarget)) setHelp(item, false);
  });
}
document.addEventListener('keydown', event => {
  if (event.key === 'Escape') helps.forEach(item => setHelp(item, false));
});
document.addEventListener('click', event => {
  if (!event.target.closest('.flash-help')) helps.forEach(item => setHelp(item, false));
});
