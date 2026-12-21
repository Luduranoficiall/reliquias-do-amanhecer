# Relíquias do Amanhecer — a saga completa

Saga de aventura e exploração da **Luduranoficiall**, em plataforma 2D que roda
direto no navegador, sem instalar nada. A arqueóloga Marina Duarte entra no
vale fictício de Aurória atrás das cinco Relíquias do Amanhecer, artefatos de
pedra e luz deixados por um povo antigo que sumiu. História, mapa, fases,
personagens e arte são criação 100% original da Luduranoficiall.

A saga está completa: **5 capítulos, 14 fases e 45 níveis**, com mapa do vale
ligando os capítulos, dificuldade crescente, um mecanismo novo por trecho
(sempre ensinado por um aviso na tela, no momento em que aparece) e a tela de
conclusão com as cinco relíquias guardadas no final.

## Os capítulos

1. **A Selva de Verdemar** — a chegada ao vale: trilha da cachoeira, cipós,
   balanço sobre o abismo, alavancas antigas e a primeira relíquia.
2. **O Templo das Engrenagens** — engrenagens vivas, alavanca de inversão que
   muda o rumo de todas as máquinas, plataformas de contrapeso e a ordem certa
   das alavancas.
3. **A Tumba do Fogo Eterno** — poços de lava, chamas em ritmo, pedras que
   esquentam e esfriam, portão de chamas e chuva de brasas.
4. **O Pico das Nuvens** — rajadas de vento, gelo escorregadio, neve que
   desaba, correntes de ar ascendentes, estalactites e a fera alada.
5. **A Cidade Submersa** — o final, debaixo do Lago Fundo: nado com fôlego e
   bolhas de ar, correntes submarinas, comportas que enchem e esvaziam
   câmaras, criaturas aquáticas e a luz dos cristais na profundidade.

## Como jogar

- Andar: setas ou WASD (no celular, botões na tela)
- Pular: ESPAÇO ou J
- Atirar (pistolas duplas): X ou K (no celular, botão ATIRAR)
- Interagir (alavanca): E (no celular, botão USAR)
- Voltar ao mapa: M ou ESC
- Escalar cipó: encostar e segurar ↑ / ↓
- Balanço: pendurar na barra, balançar com ← → e pular no embalo
- Nadar (Capítulo 5): setas ou WASD nas quatro direções; ESPAÇO dá o impulso
  e salta para fora com a cabeça fora da água. O fôlego dura 12 segundos
  mergulhado: a superfície e as bolhas de ar refazem o ar.

São 3 corações por tentativa. Cair ou perder os corações devolve Marina ao
último ponto firme ou encerra a expedição, e dá para tentar o nível de novo.
O progresso (níveis desbloqueados, capítulos feitos e recorde de pontos) fica
salvo no aparelho.

## Como foi feito

Tudo em **C++ puro**: lógica, física, níveis, renderização (quadro de 640x360
desenhado pixel a pixel), fontes de texto, HUD, avisos de comando, mapa da
saga, partículas e botões de toque vivem em `src/game.cpp`, compilado para
WebAssembly direto com clang/wasm-ld, sem Emscripten e sem biblioteca padrão
(o jogo traz as próprias funções de memória e matemática). O JavaScript de
`index.html` é só a casca mínima: carrega o wasm, copia o quadro para a tela,
entrega teclado e toque ao núcleo e guarda o progresso no aparelho.

Nota de visual honesta: é um plataforma 2D web leve, com cenários em camadas
e sprites desenhados por código, com paleta própria por fase. A proposta é a
aventura e o ritmo de exploração, sem prometer gráfico de console.

## Como rodar

Sirva a pasta por HTTP e abra `index.html`:

    python3 -m http.server

Para recompilar o núcleo a partir do código-fonte:

    ./build.sh

## Testes

A saga foi provada jogando, com suíte automatizada (Puppeteer) que joga os
45 níveis do começo ao fim com um piloto automático, confere cada mecanismo
novo um a um, testa a migração dos salvamentos de quem jogou capítulos
anteriores e roda também em celular emulado. Última rodada: **78/78
verificações OK, zero erros de console**.

## Créditos

Jogo criado e desenvolvido pela Luduranoficiall.
Site: https://www.luduranoficiall.com — Vitrine de jogos:
https://www.luduranoficiall.com/jogos

Nenhum material externo foi usado: arte, fontes de texto e sons (não há sons)
são gerados por código neste pacote.
