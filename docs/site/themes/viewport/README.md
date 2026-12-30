# Viewport

A dark Hugo theme for a documentation site: a grouped sidebar, a title search, code blocks with a Copy button,
figure strips, wide tables that scroll, and a home page with a hero, a strip of facts, cards and a gallery.
The theme names no product: the brand, the menus, the sidebar and the home page all come from the site.

Hugo 0.146 or newer (the template layout of 0.146, table render hooks). Built and checked with 0.152.2 and 0.170.1.
No build step, no npm, no Sass: three stylesheets and one script in `assets/`.

## Install

Copy `themes/viewport/` into the site and set `theme: viewport` in `hugo.yaml`. Then give the site the settings
below. A site without `data/nav.yaml` still builds: pages show no sidebar entries, crumbs or previous/next.

## Site settings

### `hugo.yaml`

```yaml
title: 'Product'                      # the brand name: <title> suffix, logo alt text
menus:
  main:                               # the header links; pageRef must name a page
    - { name: Documentation, pageRef: /docs, weight: 1 }
params:
  logo: 'brand/logo.svg'              # under static/; without it the header shows the title
  favicon: 'brand/favicon.png'
  fonts_url: 'https://fonts.googleapis.com/css2?family=...'   # optional web fonts (see tokens.css)
  description: 'One line for search engines'                  # optional; a page's own description wins
  repo:
    url: 'https://example.org/product'
    label: 'Source'                   # the header button
  footer:
    text: 'Licence line'
    link_text: 'example.org/product'  # the footer link to repo.url
  sidebar:
    summary: 'All pages'              # the button that opens the sidebar on narrow screens (end of the crumbs line)
    label: 'Documentation pages'      # its accessible name
  search_label: 'Search page titles'
  toc_label: 'On this page'           # the heading of the list of a page's sections, at the right
  banner: ''                          # a line under the header on every page (a preview build); empty: none
  viewport:
    strict_links: false               # true: a Markdown link to a missing page stops the build (default: a warning)
    toc_min: 2                        # a page lists its sections at the right when it has this many h2 headings
markup:
  goldmark:
    renderer: { unsafe: true }        # only if content carries raw HTML
    extensions:
      typographer: { disable: true }  # keep quotes, dashes and "..." in prose exactly as written
    parser:
      attribute: { block: true }      # {.warn} and {.index} after a paragraph or a list
minify:
  tdewolff:
    html: { keepQuotes: true }        # keep attribute quotes, so a link checker can read href="..."
```

### `data/nav.yaml`

One ordered list drives the sidebar, the previous/next links (which run across groups, in sidebar order), the crumbs
(`section` / group name) and the title search. Every path must name a page.

```yaml
groups:
  - name: Getting started
    section: /docs            # the crumb link, and the menu entry marked current on these pages
    pages:
      - /docs/install
      - /docs/first-run
search:                       # more search entries: section indexes and standalone pages
  - page: /docs
    group: Section
```

A page that is not listed renders with the sidebar but no crumbs and no previous/next; the menu entry of its
first section is marked current.

Several sidebars: give a group `sidebar: <name>` (default `main`). A page shows only the groups of its own sidebar, and
previous/next stays inside it, so a separate part of the site (a reference section, say) gets a sidebar of its own:

```yaml
groups:
  - name: Getting started          # sidebar "main"
    section: /docs
    pages: [/docs/install]
  - name: Specifications
    section: /reference
    sidebar: reference
    pages: [/reference/spec, /reference/notes]
```

A page that is not listed shows the sidebar named by its front matter `sidebar` (default `main`).

The header marks one menu entry current: the page itself if it is on the menu, else its section page, else the nearest
menu page that contains the section (so a deep reference page marks its section's menu entry).

### The home page

`content/_index.md` holds no body text; its front matter fills the blocks, each optional:

```yaml
title: 'Tagline'              # <title>: "Tagline | Product"
hero:
  eyebrow: 'Small caps line'
  heading: 'Big&#160;heading.'  # HTML allowed
  text: 'Lead paragraph'
  actions: [{ label: 'Read the docs', url: /docs, style: accent }, { label: 'Try it', url: '#start', style: ghost }]
  window: { title: 'file.ext', meta: 'right-hand label', image: images/hero.png, alt: '...', width: 320, height: 240,
            caption: '...', tag: { label: 'More →', url: /docs/feature } }
strip: ['Fact one', 'Fact two']
doors:   { heading: 'Start here', items: [{ kicker: '12 PAGES', title: 'Docs', text: '...', url: /docs }] }
gallery: { heading: '...', text: '...', items: [{ title: '...', file: 'scene.ext', image: images/a.png, alt: '...', url: /docs/a }] }
start:   { heading: 'Your first run', text: '...', link: { label: '...', url: /docs/install }, code: "line 1\nline 2" }
```

`url` values are site paths of pages (checked at build time), `#anchors` or external URLs; `image` values are paths under
`static/`.

## Writing content

- Code: plain fenced blocks. They render as `<pre><code>` with no highlighting, and the Copy button copies the text exactly.
  A paragraph that ends in a colon and whose last inline code is a file name labels the block, as in: The script, `build.sh`:
- Links: write site paths, `[Hiders](/docs/hiders#ids)`. They become page-relative links, so the site works under any base path.
  Paths that start with the base path, and paths relative to the page's URL, also resolve.
- Figures: `{{< figs >}}{{< fig src="images/a.png" caption="..." alt="..." >}}{{< /figs >}}` (alt defaults to the caption).
- A warning paragraph: put `{.warn}` (or `{.tip}`) on the line after it. A two-column link list: `{.index}` after the list.
- Tables are wrapped so a wide one scrolls on its own.
- "On this page": the page's `##` headings, listed at the right of a wide screen (hidden below 1100 px) when there are at least
  `toc_min` of them. Front matter `toc: false` hides the list, `toc: true` shows it for a single heading.
- A full-width page with its own markup: front matter `layout: raw`, optionally `css: [css/page.css]`, `js: [js/page.js]` (paths
  under the site's `assets/`), `layout_css: false` (leave out the docs stylesheet) and `site_footer: false`.

## Narrow screens

- Up to 1100 px (tablets) the header is one row: search is a button that opens the field over the header (Escape or the
  close button shuts it, `/` opens it), and the header leaves the screen while the reader scrolls down and comes back on
  the first scroll up.
- Up to 640 px (phones) the menu moves to a second row that scrolls sideways and starts with the current entry in view.
- Up to 860 px the sidebar opens from a button at the end of the crumbs line.
- Without JavaScript the header keeps its search field and the sidebar its own box.

## Colours and fonts

`assets/css/tokens.css` holds every colour and the three font stacks. To re-colour the site, copy it to the site's own
`assets/css/tokens.css` and change the values (the site's copy wins); the comments name what each key colour drives.
