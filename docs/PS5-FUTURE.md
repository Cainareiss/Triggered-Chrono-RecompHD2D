# Melhorias futuras do PS5

Decisões de 30/11/2026:
- Filmes: Cainã escolheu os dez vídeos em **960×720**, proporção 4:3, upscale
  tradicional Lanczos + nitidez leve. A versão 256×192 fica como alternativa.
  Os filmes do usuário não são publicados no GitHub nem incluídos no aplicativo.
- Próximo alvo autorizado: **widescreen verdadeiro**. r9 inicia a expansão
  horizontal nos mapas 3D compatíveis; ver `PS5-WIDESCREEN.md`.
- Rewind/câmera lenta e medição de 60 fps continuam adiados.

| Item | Próxima etapa | Dependência de validação |
|---|---|---|
| Rewind e câmera lenta do PC | Integrar timectl/ring ao menu PS5 e mapear comandos | Carregamento de estados confirmado no PS5; restaurar faixa/posição/fades do MSU |
| 60 fps constantes | Medir CPU/GPU em exploração, batalhas, magias e transições; criar perfis de desempenho/qualidade | Medições no console, sem confundir saída 4K com resolução interna |
| Widescreen completo | Ampliar a cobertura do protótipo r9 para 2D, batalhas e atores fora da OAM visível | Extração de poses fora da tela, bordas dos mapas e testes no PS5 |

Depois do protótipo dos filmes: avaliar MP4/H.264, formatos extraídos de PS1/DS,
sincronização baseada em timestamps, diagnóstico de arquivos e gatilhos de
eventos da história. Nenhum desses itens é anunciado como implementado.
