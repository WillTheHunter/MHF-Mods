"use strict";
(() => {
  const A = "assets/theme/";
  const letters = [..."THE WILLPOWER"].map(c => c === " " ? '<span class="gap"></span>'
    : `<span class="mhfu-letter-container"><img class="mhfu-letter" src="${A}letters/${c}.png" alt=""></span>`).join("");
  const link = (href, text) => `<li><a class="monster-hunter-nav" href="${href}">${text}</a></li>`;
  document.body.insertAdjacentHTML("afterbegin", `
  <header id="header">
    <div class="header-title"><a class="willys-text" href="index.html" aria-label="The Willpower, home">${letters}</a></div>
    <p class="monster-hunter-text">Personal site for Monster Hunter</p>
    <nav><ul>${link("index.html", "Home")}${link("index.html?game=fw5", "Forward.5")}${link("index.html?game=g52", "G5.2")}
      <li class="dropdown"><a class="monster-hunter-nav" href="#" onclick="return false">Extra</a><ul class="dropdown-content">
        ${link("https://github.com/WillTheHunter/MHF-Mod-Manager", "Mod Manager")}${link("https://github.com/WillTheHunter/MHF-Mods", "Report a problem")}
      </ul></li></ul></nav>
  </header>`);
  document.body.insertAdjacentHTML("beforeend", `
  <button id="toggleBarsBtn" class="monster-hunter-nav" type="button">Hide Bars</button>
  <footer id="sitefooter">
    <div class="footer-content"><p class="footer-text"><span class="monster-hunter-footer">Copyright © WillTheHunter</span> <span class="footer-year">2026</span></p>
    <img class="footer-logo" src="${A}logo1.png" alt=""></div>
    <button id="themeToggle" class="footer-theme-toggle" type="button" aria-label="Toggle dark or light theme"><img class="theme-icon" alt=""></button>
  </footer>`);
  const $ = id => document.getElementById(id);
  const header = $("header"), footer = $("sitefooter"), bars = $("toggleBarsBtn");
  const icon = document.querySelector(".theme-icon");
  const setTheme = dark => {
    document.body.classList.toggle("dark-theme", dark);
    icon.src = A + (dark ? "light.png" : "dark.png");
    document.querySelector(".footer-logo").src = A + (dark ? "logo2.png" : "logo1.png");
    try { localStorage.setItem("theme", dark ? "dark" : "light"); } catch {}
  };
  let saved; try { saved = localStorage.getItem("theme"); } catch {}
  setTheme(saved === "dark");
  $("themeToggle").onclick = () => setTheme(!document.body.classList.contains("dark-theme"));
  bars.onclick = () => {
    const hide = !header.hidden;
    header.hidden = footer.hidden = hide;
    bars.textContent = hide ? "Show Bars" : "Hide Bars";
    fit();
  };
  const fit = () => document.body.style.setProperty("--top", (header.hidden ? 20 : header.offsetHeight + 24) + "px");
  new ResizeObserver(fit).observe(header);
})();
