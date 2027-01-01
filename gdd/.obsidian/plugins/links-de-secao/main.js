// The links in these documents name a section the way GitHub and the project's document checker do:
// "#main-turret-machinery". Obsidian only matches the heading's own text, so those links open the file
// but stay at the top. This plugin translates the link as it is opened or previewed. It never edits a file.
const { Plugin, WorkspaceLeaf, parseLinktext, resolveSubpath, stripHeadingForLink } = require("obsidian");

// Same rule as Get-VoidAgentMarkdownAnchors in the document checker
const slug = (heading) => heading.normalize("NFC").replace(/\[([^\]]+)\]\([^)]+\)/g, "$1").toLowerCase()
  .replace(/[^\p{L}\p{Mn}\p{Nd}\p{Pc}\- ]/gu, "").replaceAll(" ", "-");

function decode(text) {
  try { return decodeURIComponent(text); } catch { return text; }
}

// "#slug" to "#Parent heading#Heading". The parents tell repeated headings apart
function headingPath(headings, subpath) {
  const wanted = decode(subpath.slice(1)).normalize("NFC").toLowerCase();
  const repeats = new Map(), parents = [];
  for (const heading of headings) {
    while (parents.length && parents.at(-1).level >= heading.level) parents.pop();
    parents.push(heading);
    let name = slug(heading.heading);
    const count = repeats.get(name);
    repeats.set(name, (count ?? -1) + 1);
    if (count !== undefined) name += `-${count + 1}`;
    if (name === wanted) return "#" + parents.map((h) => stripHeadingForLink(h.heading)).join("#");
  }
  return null;
}

module.exports = class SectionLinks extends Plugin {
  onload() {
    const translate = (link, source) => this.translate(link, source);

    // Every click, new tab, split and drag ends here
    const leaf = WorkspaceLeaf.prototype, open = leaf.openLinkText;
    leaf.openLinkText = function (link, source, ...rest) {
      return open.call(this, translate(link, source), source, ...rest);
    };
    this.register(() => { leaf.openLinkText = open; });

    // The page preview that shows while the mouse is over a link
    const { workspace } = this.app, trigger = workspace.trigger;
    workspace.trigger = function (name, data, ...rest) {
      if (name === "hover-link" && data?.linktext) data = { ...data, linktext: translate(data.linktext, data.sourcePath) };
      return trigger.call(this, name, data, ...rest);
    };
    this.register(() => { workspace.trigger = trigger; });
  }

  translate(link, source) {
    const { path, subpath } = parseLinktext(link);
    if (!subpath) return link;
    const { metadataCache } = this.app;
    const file = metadataCache.getFirstLinkpathDest(path, source ?? "");
    const cache = file && metadataCache.getFileCache(file);
    if (!cache?.headings || resolveSubpath(cache, subpath)) return link; // Obsidian already finds it
    const found = headingPath(cache.headings, subpath);
    return found ? path + found : link;
  }
};
