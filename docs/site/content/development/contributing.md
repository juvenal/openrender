---
title: "Contributing to the documentation"
date: 2025-12-08
---

This site is built with Hugo from Markdown files in the openRender repository. Corrections and new pages are welcome as pull requests on [GitHub](https://github.com/juvenal/openrender).

## Where things are

| Path | What it holds |
|---|---|
| `docs/site/content/` | The pages, one Markdown file each. `content/manual/reference/hiders.md` is served at `/manual/reference/hiders`. |
| `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` | The text of [The development process](/development/process). Edit it there: the page is built from it. |
| `docs/site/data/nav.yaml` | The sidebar: its groups, the order of the pages in them, the previous/next links and the title search. |
| `docs/site/static/` | Images and other files served as they are, for example `static/images/` for a page's figures. |
| `docs/site/themes/viewport/` | The theme. Its `README.md` documents the site settings and what a page may use. |
| `docs/site/hugo.yaml` | The site settings: menus, the header and footer, the Markdown options. |
| `docs/tools/link-validator.sh` | The link checker the deployment runs. |

A page starts with front matter that gives at least its title:

```
---
title: "Hiders"
---
```

The theme prints the title; the page body starts with text, not with a `#` heading. A page that moves keeps its old address working with an `aliases` list in its front matter. A new page also needs a line in `nav.yaml`: a page that is not listed there still renders, but has no place in the sidebar, no crumbs and no previous/next links.

How to write a page is in [Markdown guidelines](/development/markdown-guidelines).

## Building the site

Hugo 0.146 or newer is needed; the deployment uses Hugo 0.152.2, extended edition. From `docs/site`:

```
hugo server
```

serves the site locally and reloads it as you edit. To build it and check the links as the deployment does:

```
hugo --minify
../tools/link-validator.sh public
```

The validator reads every `href` and `src` in the built pages and reports each link to a page or file that does not exist, with the page it is on. It does not check anchors within a page, or external links.

A push to `master` that changes `docs/site/` or one of the repository's files a page is built from builds the site, runs the link validator and, when both pass, publishes it on GitHub Pages (`.github/workflows/deploy-site.yml`).

## Pull requests

Send changes as a pull request against `master`. Before you open it, build the site and run the link validator. [The development process](/development/process) describes what happens next.

The renderer's tests never read the site, so a change to its pages can't break them. When a feature needs a check on its documentation, the check reads the developer documents in the repository instead.
