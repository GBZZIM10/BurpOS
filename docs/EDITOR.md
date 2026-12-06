# Editor XML de desenvolvedor (Windows e FreeBSD)

Janela **arrastável e redimensionável** desenhada por cima do shell para editar
`layouts/*.xml` ao vivo. Ao salvar, a tela aberta recarrega sozinha (hot-reload).

## Como usar
1. `Configurações > Sistema > Modo desenvolvedor = Ligado` (ou iniciar com `--dev` / `BURPOS_DEV=1`).
2. Aperte **F12** (ou `Sistema > Editor XML`). O selo `DEV F12` aparece no canto inferior esquerdo.
3. Arraste pela barra de título; canto inferior direito redimensiona; duplo clique na barra minimiza.

| Atalho | Ação |
|---|---|
| Ctrl+S | Validar e salvar (grava backup em `<dados>/editor_backups/`) |
| Ctrl+Z / Ctrl+Y | Desfazer / refazer |
| Ctrl+C / X / V / A | Copiar / recortar / colar / selecionar tudo |
| Ctrl+D | Duplicar linha |
| Tab / Shift+Tab | Indentar / desindentar (bloco selecionado também) |
| Ctrl+←/→, Home/End, PgUp/PgDn | Navegação |
| F12 | Abrir/fechar |

* Realce de sintaxe: tags, atributos, strings, `{bindings}` e `$cores do tema`.
* XML inválido **não é salvo** (a linha com erro fica em vermelho e o status mostra o motivo).
* Só edita arquivos `.xml` dentro de `layouts/` (sem caminhos externos), até 1 MB.
* Enquanto aberto, o teclado vai para o editor; o controle continua navegando o shell.

## Como desabilitar
* **Em execução:** `Modo desenvolvedor = Desligado`, ou `--no-editor` / `BURPOS_NO_EDITOR=1`
  (sobrepõem tudo, inclusive `--dev`).

## Como remover
* **Na compilação:** `cmake -DBURPOS_ENABLE_EDITOR=OFF` ou `./build.sh windows --no-editor`
  (o código do editor não entra no executável).
* **Apagando:** exclua a pasta `src/dev/`. O CMake detecta e compila sem editor, sem outros ajustes.
  Os trechos no restante do projeto ficam entre `#ifdef BURPOS_EDITOR`.
