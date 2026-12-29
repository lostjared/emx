"use strict";

const grid = document.querySelector(".grid");
const cards = Array.from(grid.children);
const filters = document.querySelectorAll("[data-filter]");
const preview = document.querySelector("#preview");
let selected;

document.querySelector(".tools").hidden = false;
for (const filter of filters) {
  filter.addEventListener("click", () => {
    for (const button of filters) button.setAttribute("aria-pressed", button === filter);
    const kind = filter.dataset.filter;
    for (const card of cards) card.hidden = kind !== "all" && card.dataset.kind !== kind;
  });
}

const nameOf = card => card.querySelector("h2").textContent;
document.querySelector("select").addEventListener("change", event => {
  const order = [...cards];
  if (event.target.value === "area") order.sort((a,b) => b.dataset.area - a.dataset.area);
  if (event.target.value === "name") order.sort((a,b) => nameOf(a).localeCompare(nameOf(b)));
  grid.append(...order);
});

function show(card) {
  selected = card;
  const image = card.querySelector("img");
  const large = preview.querySelector("img");
  large.src = image.src;
  large.alt = image.alt;
  preview.querySelector("h2").textContent = nameOf(card);
  document.querySelector("#action").replaceChildren(card.querySelector(".download").cloneNode(true));
  if (!preview.open) preview.showModal();
}

function step(amount) {
  const visible = Array.from(grid.children).filter(card => !card.hidden);
  show(visible[(visible.indexOf(selected) + amount + visible.length) % visible.length]);
}

if (typeof preview.showModal === "function") {
  for (const card of cards) {
    card.querySelector(".shot").addEventListener("click", event => {
      if (event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;
      event.preventDefault();
      show(card);
    });
  }
  preview.addEventListener("keydown", event => {
    if (event.key === "ArrowLeft") step(-1);
    if (event.key === "ArrowRight") step(1);
  });
  document.querySelector("#prev").addEventListener("click", () => step(-1));
  document.querySelector("#next").addEventListener("click", () => step(1));
  const guide = document.querySelector("#guide");
  guide.hidden = false;
  guide.addEventListener("click", () => document.querySelector("#instructions").showModal());
  for (const dialog of document.querySelectorAll("dialog")) {
    dialog.querySelector(".close").addEventListener("click", () => dialog.close());
    dialog.addEventListener("click", event => {
      if (event.target !== dialog) return;
      const box = dialog.getBoundingClientRect();
      if (event.clientX < box.left || event.clientX > box.right ||
          event.clientY < box.top || event.clientY > box.bottom) dialog.close();
    });
  }
}
