# BurpOS OTA Stable (GitHub Releases)

## Configuração do repositório

O atualizador consulta `https://api.github.com/repos/GBZZIM10/BurpOS/releases/latest`.
Repositório configurado: `https://github.com/GBZZIM10/BurpOS`. O valor padrão do CMake já aponta para `GBZZIM10/BurpOS`. Para sobrescrever em outra instalação, configure o repositório no CMake ao compilar:

```sh
cmake -S . -B build -DBURPOS_GITHUB_REPOSITORY="OWNER/REPO"
cmake --build build
```

Também é possível definir `BURPOS_GITHUB_REPOSITORY=OWNER/REPO` no ambiente do processo.
O repositório deve ser público para o acesso anônimo atual implementado.

## Publicação Stable

Crie uma GitHub Release com tag semântica, por exemplo `v1.0.1`, marcada como Latest (não prerelease nem draft). Anexe exatamente um dos assets correspondentes:

- Windows x64: `burpos-stable-windows-x64.zip`
- FreeBSD x64: `burpos-stable-freebsd-x64.tar.gz`

Gere os pacotes usando `scripts/update/package-windows.ps1` ou `scripts/update/package-freebsd.sh`.
O endpoint de Releases precisa expor `digest: sha256:...` no asset. O cliente recusa pacotes sem esse digest e valida o SHA-256 depois do download.

## O que esta etapa implementa

- Consulta da última GitHub Release Stable.
- Comparação numérica de versão.
- Seleção de asset por plataforma.
- Download para `~/.burpos/updates` (ou `BURPOS_DATA/updates`).
- Validação SHA-256 antes de marcar o pacote como pronto.
- Falha fechada: pacote inválido/incompleto é removido.

## Limitação importante da instalação

Esta integração baixa e valida o pacote, mas ainda não substitui arquivos instalados nem reinicia o shell. Isso é intencional: a substituição segura depende do destino real de instalação e de um aplicador separado, executado depois que o processo BurpOS encerrar (e, no FreeBSD, de autorização administrativa). Não execute extração de pacotes como root a partir do processo gráfico. A interface atual exibe o estado da verificação; a confirmação interativa e o aplicador/rollback ainda precisam ser conectados à tela de atualização antes de anunciar OTA como instalação automática completa.
