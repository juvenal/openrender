---
title: "Markdown guidelines"
date: 2025-12-08
---

How to write a page for this site. The site uses Hugo's Markdown (Goldmark) with the settings in `docs/site/hugo.yaml` and the Viewport theme; the theme's `README.md` is the reference for everything below. [Contributing to the documentation](/development/contributing) says where the files are and how to build the site.

## Page structure

- Front matter gives the `title`. The theme prints it as the page heading, so the body has no `#` heading: it starts with a paragraph.
- `##` headings divide the page, `###` subdivide a section. A page with two or more `##` headings gets an "On this page" list of them at the right of a wide screen. Front matter `toc: false` hides the list; `toc: true` shows it for a page with a single heading.
- Write plain, short sentences. Say what a setting does and what its default is; leave out marketing language and "Note:" labels.

## Links

Write links as site paths, without the site's base path:

```
[Attributes](/manual/reference/attributes)
[the trace attributes](/manual/reference/attributes#trace)
```

The theme turns them into links relative to the page, so the site works wherever it is served. A link to a page that does not exist is reported as a warning when the site is built. External links are full URLs. Bare URLs in the text are not turned into links. Cite a GitHub issue as "GitHub #123".

## Code

Code goes in plain fenced blocks, with no language after the opening fence: the site does not highlight code, and the Copy button copies the block exactly as written.

````
```
Hider "raytrace"
PixelSamples 4 4
```
````

A paragraph that ends with a colon and whose last inline code is a file name, such as `scene.rib`, labels the block that follows it with that name. Use it for a complete file; avoid it for a fragment.

Inline code uses single backticks: `ShadingRate`, `oshader --jit`, file names and paths.

## Warnings, tips and two-column lists

Put `{.warn}` or `{.tip}` on the line right after a paragraph to show it as a warning or a tip:

```
A shader compiled for another format is refused.
{.warn}
```

Put `{.index}` on the line right after a list of links to set it in two columns.

## Figures

Images live under `docs/site/static/`, for example `static/images/scenes/`. A row of figures, each with a caption:

```
{{</* figs */>}}
{{</* fig src="images/scenes/before.png" caption="Before" */>}}
{{</* fig src="images/scenes/after.png" caption="After" alt="The same scene with soft shadows" */>}}
{{</* /figs */>}}
```

`src` is a path under `static/` or a file of the page's own bundle; `alt` defaults to the caption. A single image can also be written as `![alt text](/images/scenes/before.png)`.

## Tables

Use Markdown tables for settings, with one row per setting: name, default, meaning. A wide table scrolls on its own.

```
| Option | Default | Meaning |
|---|---|---|
| `name` | value | What the setting does. |
```

## Text is kept as written

The site's Markdown does not change punctuation: straight quotes stay straight, `--` stays two hyphens and `...` stays three dots. Option names, flags and quoted strings in prose therefore read exactly as they are typed. Raw HTML is passed through, but write Markdown instead: a page should use the elements above and nothing else.
