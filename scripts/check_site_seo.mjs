#!/usr/bin/env node
// Post-build checks of the documentation site metadata.
// Usage: node scripts/check_site_seo.mjs [site dir] [prod|dev]

import { existsSync, readdirSync, readFileSync, statSync } from 'fs'
import { join, relative } from 'path'

const site = process.argv[2] ?? 'generated/site'
const mode = process.argv[3] ?? 'prod'
const hostname = 'https://docs.openmqttgateway.com'
// Must match srcExclude in docs/.vitepress/config.mts
const internal = /superpowers/i

const errors = []
const fail = (page, message) => errors.push(`${page}: ${message}`)

function walk(dir) {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name)
    return statSync(path).isDirectory() ? walk(path) : [path]
  })
}

const files = walk(site)
const pages = files.filter((f) => f.endsWith('.html') && !f.endsWith('404.html'))
const attr = (tag, name) => tag.match(new RegExp(`${name}="([^"]*)"`))?.[1]
const tags = (html, pattern) => html.match(pattern) ?? []
// File a production URL is served from
const target = (url) => {
  const path = url.slice(hostname.length)
  return join(site, path.endsWith('/') ? `${path}index.html` : path)
}

if (!pages.length) fail(site, 'no HTML pages generated')
if (!existsSync(join(site, 'index.html'))) fail(site, 'no index.html')

const canonicals = new Set()
const descriptions = new Map()

for (const file of pages) {
  const page = relative(site, file)
  const html = readFileSync(file, 'utf-8')

  if (internal.test(page)) fail(page, 'internal document published')

  const canonical = tags(html, /<link[^>]*rel="canonical"[^>]*>/g)
  const noindex = /<meta[^>]*name="robots"[^>]*noindex/.test(html)
  if (mode === 'dev') {
    if (!noindex) fail(page, 'dev page without noindex')
    if (canonical.length) fail(page, 'dev page with a canonical URL')
    // Nothing on a dev page may refer to its, maybe missing, production twin
    if (/<meta[^>]*property="og:url"/.test(html)) fail(page, 'dev page with og:url')
    if (html.includes('application/ld+json')) fail(page, 'dev page with JSON-LD')
  } else {
    if (noindex) fail(page, 'noindex on a production page')
    if (canonical.length !== 1) {
      fail(page, `${canonical.length} canonical links, expected 1`)
    } else {
      const href = attr(canonical[0], 'href')
      canonicals.add(href)
      if (!href.startsWith(`${hostname}/`) || target(href) !== file) {
        fail(page, `canonical ${href} does not point to this page`)
      }
    }
  }

  const description = attr(tags(html, /<meta[^>]*name="description"[^>]*>/g)[0] ?? '', 'content')
  if (!description) fail(page, 'missing description')
  else if (descriptions.has(description)) {
    fail(page, `same description as ${descriptions.get(description)}`)
  } else descriptions.set(description, page)

  for (const name of ['og:image', 'twitter:image']) {
    const tag = tags(html, new RegExp(`<meta[^>]*"${name}"[^>]*>`, 'g'))
    const image = attr(tag[0] ?? '', 'content')
    if (tag.length !== 1) fail(page, `${tag.length} ${name} tags, expected 1`)
    else if (!image?.startsWith(hostname) || !existsSync(target(image))) {
      fail(page, `${name} ${image} not found`)
    }
  }

  const scripts = [
    ...html.matchAll(/<script type="application\/ld\+json">([\s\S]*?)<\/script>/g)
  ]
  if (mode !== 'dev' && !scripts.length) fail(page, 'missing JSON-LD')
  let breadcrumbs = 0
  for (const [, json] of scripts) {
    let data
    try {
      data = JSON.parse(json)
    } catch (e) {
      fail(page, `invalid JSON-LD: ${e.message}`)
      continue
    }
    for (const node of data['@graph'] ?? [data]) {
      if (node['@type'] !== 'BreadcrumbList') continue
      breadcrumbs++
      node.itemListElement.forEach((crumb, i) => {
        if (crumb.position !== i + 1) fail(page, `breadcrumb "${crumb.name}" has a wrong position`)
        if (!crumb.item) fail(page, `breadcrumb "${crumb.name}" has no URL`)
        else if (!existsSync(target(crumb.item))) {
          fail(page, `breadcrumb "${crumb.name}" points to a missing page`)
        }
      })
    }
  }
  if (mode !== 'dev' && page !== 'index.html' && breadcrumbs !== 1) {
    fail(page, `${breadcrumbs} breadcrumb lists, expected 1`)
  }
}

const sitemap = join(site, 'sitemap.xml')
const llms = ['llms.txt', 'llms-full.txt'].map((name) => join(site, name))

if (mode === 'dev') {
  for (const file of [sitemap, ...llms]) {
    if (existsSync(file)) fail(relative(site, file), 'generated for the dev site')
  }
} else {
  if (!existsSync(sitemap)) fail('sitemap.xml', 'missing')
  else {
    const locs = new Set(
      [...readFileSync(sitemap, 'utf-8').matchAll(/<loc>([^<]*)<\/loc>/g)].map((m) => m[1])
    )
    for (const url of locs) if (!canonicals.has(url)) fail('sitemap.xml', `${url} is not a canonical URL`)
    for (const url of canonicals) if (!locs.has(url)) fail('sitemap.xml', `${url} is missing`)
  }
  for (const file of llms) {
    if (!existsSync(file)) fail(relative(site, file), 'missing')
  }
}

// Internal documents must not leak through llms.txt or the markdown copies
for (const file of files.filter((f) => /\.(md|txt)$/.test(f))) {
  const page = relative(site, file)
  if (internal.test(page) || internal.test(readFileSync(file, 'utf-8'))) {
    fail(page, 'refers to an internal document')
  }
}

if (errors.length) {
  console.error(errors.join('\n'))
  console.error(`\n${errors.length} SEO check(s) failed on ${pages.length} pages (${mode})`)
  process.exit(1)
}
console.log(`SEO checks passed on ${pages.length} pages (${mode})`)
