(function () {
  "use strict";

  var links = Array.prototype.slice.call(document.querySelectorAll(".shot-link"));
  var viewer = document.getElementById("viewer");
  var vImg = document.getElementById("v-img");
  var vCap = document.getElementById("v-cap");
  var vPrev = document.getElementById("v-prev");
  var vNext = document.getElementById("v-next");
  var vClose = document.getElementById("v-close");

  if (!viewer || !links.length) {
    return;
  }

  var items = links.map(function (a) {
    var img = a.querySelector("img");
    var cap = a.parentNode.querySelector("b");
    return {
      src: a.getAttribute("href"),
      alt: img ? img.getAttribute("alt") : "",
      cap: cap ? cap.textContent : ""
    };
  });

  var idx = 0;

  function show(n) {
    idx = (n + items.length) % items.length;
    vImg.src = items[idx].src;
    vImg.alt = items[idx].alt;
    vCap.textContent = (idx + 1) + "/" + items.length + " - " + items[idx].cap;
  }

  function close(e) {
    if (e) { e.preventDefault(); }
    viewer.hidden = true;
    vImg.src = "";
  }

  links.forEach(function (a, i) {
    a.addEventListener("click", function (e) {
      e.preventDefault();
      show(i);
      viewer.hidden = false;
    });
  });

  vPrev.addEventListener("click", function (e) { e.preventDefault(); show(idx - 1); });
  vNext.addEventListener("click", function (e) { e.preventDefault(); show(idx + 1); });
  vClose.addEventListener("click", close);
  viewer.addEventListener("click", function (e) { if (e.target === viewer) { close(); } });
  document.addEventListener("keydown", function (e) {
    if (viewer.hidden) { return; }
    if (e.key === "Escape") { close(); }
    else if (e.key === "ArrowLeft") { show(idx - 1); }
    else if (e.key === "ArrowRight") { show(idx + 1); }
  });
})();
