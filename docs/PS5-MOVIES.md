# Filmes em 720p no PS5

A pasta persistente é `/data/ct-recomp/CUTSCENES/`. Ao atualizar o aplicativo, mantenha ali os dez arquivos do seu pacote 720p. Os nomes utilizados desde a primeira conversão continuam válidos.

1. No menu **Filmes**, consulte **Filmes instalados**. Com o pacote completo, o contador mostra **10 de 10**.
2. Em **Escolher filme**, selecione um dos títulos e use **Reproduzir filme**. Se copiou arquivos pelo FTP com o jogo aberto, use **Atualizar lista**.
3. Durante a reprodução, **X** pausa ou continua. **Círculo** e **Options** pulam. No teclado, use espaço para pausar e Esc ou Enter para pular. Ao terminar ou pular, você volta ao mesmo ponto da partida.
4. **Abertura ao iniciar partida** é opcional. Reproduz a abertura antes de começar a execução do jogo quando o contador de quadros está em zero.

A pasta aceita `abertura.mpg`, `m1_ds.mpg` até `m7_ds.mpg`, `enosp1_ds.mpg` e `enosp2_ds.mpg`. O clipe de diagnóstico `teste.mpg` acompanha o aplicativo e tem uma ação própria no menu. Alguns títulos do catálogo contêm spoilers.

## Filmes durante a história

A opção **Filmes durante a história** vem ligada nas duas ROMs reconhecidas (a edição americana 1.0 e a tradução brasileira verificada). Os sete arquivos de `m1_ds.mpg` a `m7_ds.mpg` respondem a mudanças de evento entre dois quadros consecutivos. Reabrir um save depois de um evento não reproduz o filme retroativamente. Os dois filmes de final ficam na galeria porque dependem da rota concluída. Outras traduções podem usar a galeria e a abertura opcional.

Os sete vínculos passaram pelo teste dos comandos da ROM brasileira e também foram acionados no jogo emulado a partir de checkpoints preparados para cada capítulo. Após a preparação, apenas os comandos de controle avançaram a cena. Também foram conferidas a abertura, a seleção manual e a retomada de estados. Para detalhes de cada evento, incluindo spoilers, consulte [os sinais dos roteiros](STORY-MOVIE-CUES.md).

## Imagem e som

O pacote escolhido usa vídeo MPEG-1 de **960 × 720**, em 4:3, e áudio MP2 estéreo. Em uma TV 16:9, as barras laterais preservam o enquadramento. O player lê o filme por partes, pausa a simulação e o MSU e usa a fila do dispositivo de áudio do jogo como referência para o vídeo. Ao entrar no filme, uma fila de áudio em reprodução tem até 140 ms para terminar. Isso evita cortar a música que já estava pronta para sair no dispositivo. A textura é atualizada quando chega um novo quadro ou a janela precisa ser redesenhada. A pausa manual continua ativa após uma perda e recuperação de foco.

O formato aceito é MPEG Program Stream com vídeo MPEG-1, com ou sem áudio MP2. O limite de entrada é 1280 × 720 e 60 fps. A fluidez depende do aparelho e do arquivo. O decodificador usa a cadência dos quadros e das amostras, o que exige uma conversão com tempos regulares.

O player prioriza a pasta persistente. Também procura na pasta do aplicativo e nas pastas `ct-recomp/CUTSCENES` do USB. Um arquivo ausente ou ilegível tem seu nome ou o motivo da falha indicado no menu. O aplicativo e o repositório incluem apenas o clipe de teste sintético.

## Validação da reprodução

Os dez filmes da conversão 720p tocaram até o fim com áudio por SDL e apresentação OpenGL. Dos 18.822 quadros decodificados, 18.789 foram apresentados nas dez reproduções. A abertura inteira foi reproduzida em uma janela OpenGL de 1280 × 720 no computador. A correção limita a atualização da textura a uma por imagem. No mesmo ensaio, o número de quadros apresentados subiu de 2.104 para 4.682 de 4.690, com a fila de áudio vazia ao término. O ensaio usou renderização por software e uma saída de áudio simulada. Sincronismo percebido e desempenho no PS5 físico ainda precisam de conferência.
