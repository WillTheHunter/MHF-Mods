"use strict";
(() => {
  const A = "assets/theme/";
  const word = w => `<span class="word">${[...w].map(c =>
    `<span class="mhfu-letter-container"><img class="mhfu-letter" src="${A}letters/${c === "'" ? "Apostrophe" : c}.png" alt=""></span>`).join("")}</span>`;
  const title = ["WILLTHEHUNTER'S", "FRONTIER", "MODS"].map(word).join("");
  const link = (href, text) => `<li><a class="monster-hunter-nav" href="${href}">${text}</a></li>`;
  document.body.insertAdjacentHTML("afterbegin", `
  <header id="header">
    <div class="header-title"><a class="willys-text" href="index.html" aria-label="WillTheHunter's Frontier mods, home">${title}</a></div>
    <p class="monster-hunter-text">Personal site for Monster Hunter</p>
  </header>
  <nav id="side" aria-label="Site"><ul>${link("index.html", "Home")}${link("index.html?game=fw5", "Forward.5")}${link("index.html?game=g52", "G5.2")}
    ${link("https://github.com/WillTheHunter/MHF-Mod-Manager", "Mod Manager")}${link("https://github.com/WillTheHunter/MHF-Mods", "Report a problem")}</ul></nav>`);
  document.body.insertAdjacentHTML("beforeend", `
  <div id="jump"><button id="toTop" type="button">▲ Top</button><button id="toBottom" type="button">▼ Bottom</button></div>
  <footer id="sitefooter">
    <div class="footer-content"><p class="footer-text"><span class="monster-hunter-footer">Copyright © WillTheHunter</span> <span class="footer-year">2026</span></p>
    <img class="footer-logo" src="${A}logo1.png" alt=""></div>
    <button id="themeToggle" class="footer-theme-toggle" type="button" aria-label="Toggle dark or light theme"><img class="theme-icon" alt=""></button>
  </footer>`);
  const $ = id => document.getElementById(id);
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
  $("toTop").onclick = () => scrollTo({ top: 0, behavior: "smooth" });
  $("toBottom").onclick = () => scrollTo({ top: document.documentElement.scrollHeight, behavior: "smooth" });
})();
