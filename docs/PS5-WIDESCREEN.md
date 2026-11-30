# Widescreen no PS5

No menu **Visual**, selecione o renderizador **HD-2D** e depois **Proporção da tela → 16:9 adaptativo**. Se a troca de renderizador pedir reinício, feche e abra o jogo. A linha **Widescreen real** informa a composição do último quadro. A configuração continua usando `aspect=3`. No computador, use `--hd2d --aspect wide`.

## O que aparece nas laterais

- Nos campos 2D compatíveis, o renderizador lê os ladrilhos e as paletas do mapa. O centro mantém a composição do jogo. O limite de cômodo impede que a extensão revele o interior do quarto vizinho.
- Em batalhas HD-2D compatíveis, cada camada de cenário ativa precisa ter um mapa horizontal de 512 pixels. Palcos de 256 pixels manteriam o mesmo cenário repetido ao dar a volta. Eles ficam em 4:3.
- Nos dioramas de campo e do mapa-múndi compatíveis, a câmera amplia o campo de visão horizontal. A altura e a escala de referência permanecem as da visão 4:3. Em uma tela 16:9, o ganho máximo é de um terço na largura.
- A interface, os diálogos e os painéis usam a região central original. Os filmes têm proporção própria e o pacote de 960 × 720 usa 4:3.

## Quando o jogo usa 4:3

A composição precisa coincidir com o quadro exibido pelo console emulado e haver informação de mapa para as margens. Quartos estreitos, cenas roteirizadas, alguns efeitos de cor e palcos sem dados laterais usam a apresentação original. O renderizador SDL básico também usa 4:3 quando essa opção está selecionada. Em uma tela mais larga que 16:9, a expansão para em 16:9.

Os testes automatizados de OpenGL comparam o centro e leem os pixels das margens. Exercitam também a troca de paleta, os limites dos mapas, a interface e o retorno a 4:3. A cobertura varia por cena. A medição de desempenho em 1080p e 4K depende do PS5 físico.

## Conferência com a ROM brasileira

Na entrada da Feira do Milênio (mapa `005`) e na praça do sino (`1B7`), o renderer OpenGL abriu as laterais nos três visuais testados. No diorama, o jogo pode usar composição plana quando a cena exige. O modo plano também consulta rolagem, brilho e mistura de cores linha por linha. Nas margens, as poses disponíveis dos NPCs respeitam a visibilidade definida pelo roteiro.

Na praça, o teste comparou a margem esquerda antecipada com a imagem que o próprio SNES emulado revelou 48 quadros depois, ao caminhar para a esquerda. Em 8.316 pontos amostrados, 95,23% coincidiram com tolerância de 12 níveis por canal. Na outra direção, a margem direita coincidiu em 97,31% com a região que o console havia mostrado 48 quadros antes. O controle com a imagem espelhada para a margem esquerda coincidiu em 9,31%. O movimento de personagens e a animação das peças podem mudar os pixels entre os dois instantes.

Comparando 4:3 e 16:9 **no mesmo instante**, o centro de 480 × 360 no visual Original coincidiu em mais de 99,97% dos pixels nas duas áreas. Os demais variaram até um nível por canal. Com iluminação HD-2D, a luz do cenário adicional também influencia as bordas do centro. Na caminhada da praça, o 16:9 manteve-se ativo por 705 quadros seguidos após a estabilização. O quarto, o trecho do mapa-múndi e a batalha de Gato mantiveram 4:3. Na luta foram 1.000 quadros observados em cada visual. A extensão em batalha foi verificada em um cenário de teste com páginas horizontais distintas na memória de vídeo.
