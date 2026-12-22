# PRODUCT — waveod Studio (app Android)

## O que é

O controle remoto nativo da pedaleira **Sonicake Matribox II Pro (QME-200)** rodando o firmware **waveod**.
O app fala com o pedal por **USB MIDI** (protocolo waveod 8–18) e é a mesma mesa de trabalho do
waveod Studio no desktop, no tablet/celular.

## Para quem

Quem tem a pedaleira e quer editar a cadeia, os presets e os efeitos sem soltar o instrumento — no palco,
no ensaio ou em casa. Não é um app de demonstração: a fonte da verdade é sempre o pedal.

## Trabalhos que o app faz

1. **Cadeia** — ver o preset como o pedal toca, ligar/desligar blocos, girar knobs, trocar/remover/mover/
   inserir blocos, copiar e colar bloco, roteamento Série/Paralelo/Dual L/R (3 linhas), cenas, volume e tempo.
2. **Presets** — carregar, renomear, copiar, mover, backup `.wvbak`, packs `.wvpack`, favoritos `.wvfav`.
3. **Efeitos** — a biblioteca do pedal e a **wvlib** da comunidade (buscar, ler o descritor, instalar e testar).
4. **NAM/Clone**, **IRs**, **Capturas de timbre** (as 50 memórias: lista, detalhes, renomear, apagar) e
   **Bateria** (incluindo importar `.mid`).
5. **Global** — todos os ajustes do pedal, com os nomes e opções que o firmware mostra.
6. **Desempenho** — perfil ao vivo, bench de amp e bench de um `.c` compilado no aparelho.
7. **Pedal** — informação, latência, flash, firmware, reamp e level.

## Princípios

- **O pedal manda.** Toda edição vai ao pedal e a tela seguinte mostra o que ele respondeu; nada é simulado
  quando o pedal está conectado.
- **Nativo, não página.** Compose/Material 3; nenhuma WebView.
- **Offline por padrão.** Só a wvlib (catálogo da comunidade) e o updater usam a rede.
- **Uma tela por trabalho.** As dez telas ficam visíveis na barra de abas; nada de esconder a navegação.
- **A identidade é a do pedal.** Preto quase absoluto, âmbar nas ações, uma cor por menu de efeito, Barlow Semi
  Condensed nos nomes e IBM Plex nos valores.

## Fora de escopo

- Ser um DAW, um editor de áudio ou um substituto do Studio no desktop.
- Funcionar sem o firmware waveod (o app explica e para na tela de conexão).
- Modo demonstração: sem pedal, o app procura o pedal; não inventa uma cadeia.
