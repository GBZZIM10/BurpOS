# BurpOS Home em XML

A tela inicial agora e renderizada por `layouts/home.xml` atraves do `XmlScreen`.
O arquivo XML controla a composicao visual: imagens, gradientes, vinhetas, navegacao,
perfil, relogio, capa, titulo, metadados, descricao, botoes, toast e dialogos.

## Responsabilidades

- `layouts/home.xml`: posicoes, dimensoes, cores, fontes, imagens, estados visuais e composicao.
- `src/interface/home.cpp`: alimenta o `DataModel` com o item selecionado, perfil, relogio,
  metadados, estado de favoritos e estados de dialogo; continua tratando os comandos.
- `src/interface/home.hpp`: integra `HomeScreen` ao `XmlScreen`.
- `src/interface/layout/layout_engine.cpp`: aceita `opacity="{variavel}"` para permitir
  transicao de opacidade de imagens declarada no XML.

## Dados dinamicos disponiveis no XML

`{background}`, `{background_previous}`, `{background_alpha}`,
`{background_previous_alpha}`, `{cover}`, `{game_title}`, `{metadata}`,
`{description}`, `{primary_action}`, `{favorite_label}`, `{clock}`,
`{profile_initial}`, `{message}` e os indicadores `has_item`, `is_media`,
`menu_open`, `confirm_open`, `message_visible`, `can_uninstall`, `nav_active_N`,
`button_active_N`, `menu_active_N`, `confirm_yes_active` e `confirm_no_active`.

## Personalizacao

Edite `layouts/home.xml` para mudar a aparencia e o posicionamento da Home.
As dimensoes podem ser valores absolutos ou percentuais. As imagens de fundo e capa
continuam vindo dos campos `art` e `cover` do `app.ini` de cada jogo/aplicativo.

O comportamento de teclado/controle, inicializacao de jogos, favoritos, detalhes e
remocao continua no C++; a camada visual da Home nao desenha mais esses elementos
manualmente em `HomeScreen::draw()`.
