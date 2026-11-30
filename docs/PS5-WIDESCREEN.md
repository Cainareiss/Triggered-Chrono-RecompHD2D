# r9 — protótipo de widescreen verdadeiro

Ativação: **Visual → HD-2D diorama 3D** (ou o preset 3D leve), depois
**Proporção da tela → 16:9 real (3D experimental)**. A linha **Widescreen real**
mostra se o cenário foi ampliado ou se está em 4:3. A escolha é salva no mesmo
settings.ini, como `aspect=3`; os valores anteriores 0/1/2 permanecem iguais.
CLI: `--hd2d --preset hd2d3d --aspect wide`.

## Comportamento

- Nos mapas 3D compatíveis, o frustum aumenta nas laterais, conservando distância
  da câmera, campo vertical e densidade dos sprites da visão 4:3 de mesma altura.
  Em uma tela 16:9, isso oferece 33% mais largura de cenário, não zoom ou Stretch.
- Em uma janela 16:10, a expansão ocupa a largura disponível; telas mais largas
  que 16:9 mantêm barras. Não há corte vertical para forçar 16:9.
- HUD, diálogos, texto HD e painéis refeitos continuam na área central 4:3.
- A câmera respeita os limites da área conectada e pode deslocar-se lateralmente
  perto das bordas. A expansão não altera colisões, movimento ou lógica do jogo.
- O gate de correspondência com o console continua obrigatório. A expansão só
  entra após terminar a transição segura para 3D. Incompatibilidade volta
  imediatamente para 4:3, sem tentar esticar o quadro de fallback.
- Esticar permanece uma opção independente. No modo real, as barras de fallback
  são pretas; não usam cópias borradas do cenário.

## Cobertura e limites

Este é um **protótipo de cenário 3D**, não widescreen completo do jogo.

- Campos amplos e mapa-múndi reconstruído podem expandir.
- Quartos estreitos, cenas roteirizadas, Mode 7, batalhas, diagnósticos e trechos
  que requerem composição exata continuam em 4:3. Os presets puramente 2D também.
- NPCs, inimigos e efeitos ainda dependem dos sprites que o jogo emite na OAM.
  Um objeto que o jogo oculta fora dos 256 pixels originais pode aparecer apenas
  ao entrar nessa área. A próxima etapa é exportar poses fora da tela; não foi
  inventado um sprite para preencher essa lacuna.
- Mudanças 4:3/16:9 ao entrar em uma cena incompatível são intencionais.
- Filmes permanecem em 4:3, inclusive a versão 960×720 escolhida por Cainã.

O gate do mapa-múndi também passa a usar o stride correto de 256 tiles por
linha; antes usava os 128 tiles dos campos e podia rejeitar uma cena correta.
O teste de linhas alternadas falhou antes dessa correção e passou depois.

## Validação

`test_widescreen` usa OpenGL real com leitura dos pixels de uma cena sintética:
verifica que um tile fora da vista original aparece, que a geometria central e o
HUD mantêm posição/tamanho, que texto HD e painéis não alargam e que a escala de
renderização de 67% mantém a interface. Exercita o caminho do mapa-múndi e os
fallbacks para cenas exatas, efeitos de cor, cenas roteirizadas, 2D, batalhas e
mapas estreitos. Os outros testes de cena, filme e configurações continuam.

Ainda precisa de teste físico PS5 em mapas reais, NPCs nas margens, salas,
transições e diferentes resoluções. Compilação nativa e testes sintéticos não
comprovam que o jogo inteiro já funciona em widescreen nem resolvem, por si,
o problema de boot anteriormente relatado.

Resultado local do r9: 9 verificações CTest passaram (filmes, widescreen,
HD-2D, configurações, cenas e separação entre motor/jogo). Os testes de
widescreen e HD-2D também passaram com ASan/UBSan; detecção de vazamentos
ficou desligada pela limitação do executor. A compilação nativa PS5 com
LLVM 19 concluiu com 332 imports de 9 módulos e validação SELF/apresentação.
