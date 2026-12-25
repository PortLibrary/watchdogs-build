"use strict";
const $ = id => document.getElementById(id);
let games, game, url, payload, iso;
const basename = entry => entry.path.split("/").pop();
function resetFile() {
  if (url) URL.revokeObjectURL(url);
  url = null;
  payload = null;
  $("result").hidden = true;
  $("status").textContent = "";
}
function chooseGame() {
  resetFile();
  iso = null;
  $("choose").textContent = "Choose ISO from Files";
  game = games[$("game").selectedIndex];
  location.hash = game.repo;
  $("info").textContent = games.length + " ports · " + game.files.length + (game.files.length === 1 ? " required file · Disc " : " required files · Disc ") + game.disc;
  $("port").textContent = game.repo;
  $("source").href = "https://github.com/ibuhs/" + game.repo + "/tree/" + game.revision;
  $("media").textContent = "Use Disc " + game.disc + " · Media ID " + game.media + ".";
  $("prompt").value = `Set up ${game.title} from https://github.com/ibuhs/${game.repo}. Create a NEW PRIVATE repository from the template https://github.com/ibuhs/xbox360-ipa named ${game.repo.toLowerCase()}-build. Verify that the new copy is private before continuing. Run prepare.yml on its main branch with game=${game.repo}. Wait for success and send me the private draft release link, required filenames and build workflow link. Do not change the original repos or ask me for tokens or game files. I will attach my own files on GitHub and publish the draft myself. That triggers the build, so do not start a second one. If you lack permissions, give me the remaining phone steps.`;
  $("files").replaceChildren();
  for (const entry of game.files) {
    const button = document.createElement("button");
    button.textContent = basename(entry);
    button.disabled = true;
    button.onclick = () => readFile(entry,button);
    $("files").append(button);
  }
  updateLinks();
}
async function readFile(entry, button) {
  resetFile();
  $("status").textContent = "Checking " + entry.path + "…";
  const controls = [$("game"), $("choose"), ...$("files").children];
  controls.forEach(c => c.disabled = true);
  try {
    const file = await extract(iso,entry);
    payload = {files:[file]};
    url = URL.createObjectURL(file);
    $("save").href = url;
    $("save").download = file.name;
    $("save").textContent = "Download " + file.name;
    $("share").hidden = !(navigator.share && navigator.canShare?.(payload));
    $("result").hidden = false;
    $("status").textContent = "Verified · " + file.name + " · Save this file before selecting another.";
    button.textContent = "✓ " + file.name;
  } catch (e) {
    $("status").textContent = e.name === "Error" ? e.message : "Couldn’t read the image. Save the full ISO on this device and try again.";
  } finally {
    controls.forEach(c => c.disabled = false);
  }
}
$("choose").onclick = () => $("iso").click();
$("iso").onchange = event => {
  if (!event.target.files.length) return;
  resetFile();
  iso = event.target.files[0];
  event.target.value = "";
  $("choose").textContent = "Change ISO";
  Array.from($("files").children).forEach((b,i) => {
    b.disabled = false;
    b.textContent = "Extract " + basename(game.files[i]);
  });
  if (game.files.length === 1) $("files").firstChild.click();
  else $("status").textContent = "Tap each file above and save it separately.";
};
$("share").onclick = async () => {
  try { await navigator.share(payload); }
  catch (e) { if (e.name !== "AbortError") $("status").textContent = "Tap Download to save this file."; }
};
$("copy").onclick = async () => {
  try {
    await navigator.clipboard.writeText($("prompt").value);
    $("copy").textContent = "Copied ✓";
  } catch {
    $("prompt").focus();
    $("prompt").select();
    $("copy").textContent = "Text selected · Tap Copy";
  }
  setTimeout(() => $("copy").textContent = "Copy setup prompt",2000);
};
for (const id of ["manual","ai"]) $(id).onclick = () => {
  $("manual").setAttribute("aria-pressed", String(id === "manual"));
  $("ai").setAttribute("aria-pressed", String(id === "ai"));
  $("agent").hidden = id === "manual";
  $("direct").hidden = id !== "manual";
};
function updateLinks() {
  const repo = $("repo").value.trim().replace(/^https:\/\/github\.com\//i,"").replace(/\/$/,"");
  const valid = /^[a-z0-9][a-z0-9-]{0,38}\/[a-z0-9_-][a-z0-9_.-]{0,99}$/i.test(repo) &&
    !/^ibuhs\/(xbox360-ipa|ac3ios)$/i.test(repo) &&
    !games.some(g => ("ibuhs/"+g.repo).toLowerCase() === repo.toLowerCase());
  $("hint").textContent = valid ? "Check that " + repo + " is private before uploading." :
    "Enter your own private owner/name. This guide cannot check visibility.";
  for (const id of ["releases","runs"]) {
    $(id).hidden = !valid;
    $(id).removeAttribute("href");
    if (valid) $(id).href = "https://github.com/" + repo + (id === "runs" ? "/actions/workflows/build.yml" : "/releases");
  }
}
$("repo").oninput = updateLinks;
$("game").onchange = chooseGame;
fetch("catalog.json").then(r => r.json()).then(data => {
  games = data;
  $("game").replaceChildren(...games.map(g => new Option(g.title,g.repo)));
  const match = games.find(g => g.repo === location.hash.slice(1));
  $("game").value = match?.repo || "Halo4iOS";
  chooseGame();
  $("content").hidden = false;
}).catch(() => $("info").textContent = "Unable to load the catalog. Refresh this page.");
