# BurpOS architecture notes

## Existing shared runtime

- `core/`: input actions, runtime state and portable data paths.
- `core/platform/`: compile-time selected platform key/input helpers.
- `interface/renderer.*`: active SDL2 renderer and image/font caches.
- `interface/layout/`: XML parsing, templates/includes, data binding and layout.
- `interface/navigation/focus_manager.*`: controller/keyboard focus traversal.
- `interface/events/`: small typed event bus and InputAction adapter.
- `interface/components/`: renderer-backed reusable Button, Card, Image, Panel and Text primitives.
- `interface/animation/`: deterministic time-based interpolation and screen transition values.
- `interface/rendering/`: shared shadow/effect helpers and optional shader source.
- `interface/theme/`: XML theme values.
- `interface/hub.*`: screen datasets, command dispatch, settings and navigation history.
- `system/`: library, media, process launching, browser URL validation, store, audio and telemetry.

## XML layout conventions

A screen document uses an `<interface>` root, one `<screen>` root element, optional
`<include src="..."/>` files and reusable `<template name="...">` declarations.
A `<use template="..."/>` instance inherits the template's first child and can
override its attributes. The current layout engine recognizes `screen`, `panel`,
`text`, `button`, `image`, `navigation`, `grid`, `list` and `carousel` elements.
Data fields use `{field}`, model variables use `{variable}`, and dataset field
references use `{@dataset.field}`. Theme colors and numeric values can be
referenced as `$theme_key`.

## Independent home destinations

The Home navigation now opens dedicated `Games`, `Media`, `Library`, `Store`,
`Applications`, `Downloads`, `Search`, `Notifications`, `Settings` and `Profile`
destinations. Games and Applications use independent XML screen instances and
independent data models. Games filters to installed games; Applications filters
to installed applications; Media remains sourced from the media manager.
`Hub` maintains a back stack for nested destinations and details views.

## Boundaries that remain explicit

The renderer used at runtime remains SDL2. The component classes are reusable
renderer primitives; the XML engine still uses its own built-in element renderer
rather than dynamically registering arbitrary C++ component types. XML does not
yet expose every renderer feature as a configurable attribute.

The current web destination uses a validated URL/search workflow and launches
an installed external browser in kiosk mode. It is not an embedded browser
control. Native WebView2 and WebKitGTK embedding are not implemented in this
revision.

The OpenGL renderer files are optional extension scaffolding, not an active
rendering backend. Native Wi-Fi state changes are not enabled; privileged system
operations must be delegated to a separately reviewed administrative service.

## Interface estilo PS5 e ferramentas de desenvolvimento
* `HomeScreen`: abas, carrossel com anel de foco branco, dicas de botões (✕ ○ □ △) e
  **Central de Controle** (botão Guide / F2 / Home) com notificações, downloads, perfil,
  configurações, hardware e energia.
* `uiw::hints()` / `uiw::glyph()` (widgets.hpp) desenham as dicas de controle nas telas do Hub.
* `Renderer` reage a mudanças de tamanho da janela (SDL event watch).
* Editor XML de desenvolvedor: ver `docs/EDITOR.md` (`src/dev/`).
