// Light / dark theme with a circular reveal from the toggle button.
// Pure DOM attribute change: never reloads the page, so an open serial
// connection is never affected (shared with the CORE5 site).

const KEY = "core5-theme";
const root = document.documentElement;
const reducedMotion = () => matchMedia("(prefers-reduced-motion: reduce)").matches;

function apply(theme) {
  root.dataset.theme = theme;
  try { localStorage.setItem(KEY, theme); } catch (e) { /* private mode */ }
}

export function initTheme(button) {
  // Follow the OS setting until the user picks a theme manually.
  matchMedia("(prefers-color-scheme: light)").addEventListener("change", (e) => {
    let saved = null;
    try { saved = localStorage.getItem(KEY); } catch (err) { /* ignore */ }
    if (!saved) root.dataset.theme = e.matches ? "light" : "dark";
  });

  button.addEventListener("click", () => {
    const next = root.dataset.theme === "dark" ? "light" : "dark";

    if (reducedMotion()) { apply(next); return; }

    if (!document.startViewTransition) {
      root.classList.add("theme-fade");
      apply(next);
      setTimeout(() => root.classList.remove("theme-fade"), 400);
      return;
    }

    const r = button.getBoundingClientRect();
    const x = r.left + r.width / 2;
    const y = r.top + r.height / 2;
    const radius = Math.hypot(Math.max(x, innerWidth - x), Math.max(y, innerHeight - y));

    const transition = document.startViewTransition(() => apply(next));
    transition.ready.then(() => {
      root.animate(
        { clipPath: [`circle(0px at ${x}px ${y}px)`, `circle(${radius}px at ${x}px ${y}px)`] },
        { duration: 450, easing: "cubic-bezier(.4, 0, .2, 1)", pseudoElement: "::view-transition-new(root)" }
      );
    }).catch(() => { /* transition skipped: theme already applied */ });
  });
}
