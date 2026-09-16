# Subsistema IR (receptor + emissor)

O firmware cria e usa estas pastas no cartão:

  /ir/remotes.json          perfis de controles (nome + tecla -> slot aprendido)
  /ir/last.json             ultimo sinal capturado (buffer de trabalho)
  /ir/learned/slotNN.json   sinais copiados do controle original (ate 24 slots)

## Como usar

1. Tile "IR COPIAR" -> ARMAR COPIA -> aponte o controle original para o
   receptor IR (GPIO18) e aperte a tecla.
2. SALVAR  -> grava o sinal em /ir/learned/slotNN.json
3. BIND    -> liga o sinal a uma tecla do grid do tile "IR REMOTE"
4. Depois basta apertar a tecla no grid (o sinal copiado tem prioridade sobre
   o catalogo de marcas).

Os arquivos sao JSON legivel — da para editar no PC e levar de volta ao cartao.
Veja docs/IR.md para o formato completo e o mapa de pinos (RX=18, TX=47).
