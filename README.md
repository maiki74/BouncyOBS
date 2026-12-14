# BouncyOBS

Fonte de avatar 2D para OBS Studio com respiração, troca de expressão e pulo vertical sincronizados com o áudio. Menus em português. O plugin funciona sozinho, sem scripts, Image Reaction ou ShaderFilter.

**[Baixar instalador para Windows x64](https://github.com/maiki74/BouncyOBS/releases/latest/download/BouncyOBS-Setup.exe)** · [ZIP e hashes SHA-256](https://github.com/maiki74/BouncyOBS/releases/latest)

## Instalar

1. Feche o OBS Studio. Execute `BouncyOBS-Setup.exe` como administrador e confirme a instalação. O instalador não possui assinatura digital.
2. Abra o OBS e escolha **Fontes → + → BouncyOBS • Avatar reativo**.
3. Escolha a imagem em repouso e, se quiser, a imagem falando. Use duas imagens com o mesmo enquadramento, de preferência PNG ou WebP transparente. Você também pode usar GIFs.
4. Selecione uma fonte de áudio que já esteja no OBS. Para conferir o movimento sem áudio, marque **Testar sem microfone**. Desmarque para voltar ao microfone.
5. Se estiver migrando de outro avatar, oculte a fonte antiga quando a nova estiver pronta. A instalação preserva as cenas. Evite aplicar um segundo filtro de movimento à nova fonte.

Para instalar manualmente, extraia a pasta `bouncy-obs` do ZIP em `%ProgramData%\obs-studio\plugins\`. O arquivo deve ficar em `bouncy-obs\bin\64bit\bouncy-obs.dll`. No OBS portátil, coloque só a DLL em `obs-plugins\64bit\` da cópia portátil. Para desinstalar, feche o OBS e remova a DLL instalada.

## Ajustes

| Controle | Padrão | Resultado |
| --- | --- | --- |
| Abrir a boca | −38,7 dB | Um valor mais próximo de zero exige voz mais alta. |
| Suavidade da boca | 0,90 | Suaviza a troca das duas imagens. |
| Tremer ao falar | Ligado | Pulo vertical sem vibração lateral. Desligar preserva a troca de expressão. |
| Sensibilidade da voz | −54 dB | O movimento começa nesse nível e ganha força ao longo de 15 dB. |
| Altura, velocidade e elasticidade | 22 px, 3,9 pulos/s, 0,038 | Ajustam o pulo e a compressão na aterrissagem. |
| Respiração | 22 px a cada 1,7 s | A inspiração ocupa 49% do ciclo. O controle do tronco começa em 66%. |
| Transição | 150 ms / 350 ms | Duração da entrada e da saída para uma mudança completa de intensidade. |

Se o avatar pular com ruído de fundo, aumente a sensibilidade em dB de −54 para −48, por exemplo. Se a boca não abrir, experimente baixar o limiar de abertura para −45 dB. Para uma volta mais lenta ao repouso, experimente 500 ms.

O grupo **Imagens e voz** também permite reiniciar cada GIF ao trocar de expressão, descarregar as imagens quando a fonte estiver oculta e aplicar alfa em espaço linear. A correção de cor pode ser adicionada em **Filtros → Correção de cor** do próprio OBS.

## Compilar

Testado em Windows x64 com OBS Studio 33.0.3 instalado no local padrão, Python e PowerShell. Baixe e extraia o [código do OBS 33.0.3](https://github.com/obsproject/obs-studio/archive/refs/tags/33.0.3.zip). Na pasta do BouncyOBS, ajuste o caminho da última linha para a pasta que contém `libobs`.

```powershell
# PowerShell · compilação local · Windows x64
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install ziglang==0.14.1 pefile==2024.8.26
.\.venv\Scripts\python.exe build.py C:\src\obs-studio-33.0.3
```

O script gera a biblioteca de importação a partir do OBS instalado, incorpora o efeito gráfico na DLL e inclui a DLL no instalador. Os dois arquivos ficam em `build`.

## Verificação

No OBS 33.0.3 portátil, a fonte foi carregada com duas imagens WebP e uma fonte de mídia com tom de 440 Hz. Foram conferidos repouso, fala, pulo, retorno ao silêncio, fala com pulo desligado e ocultar/exibir. O teste do instalador verificou a DLL incorporada sem executar uma instalação no sistema.

## Licença

GPL-2.0-or-later. Consulte [LICENSE](LICENSE). O OBS Studio e as imagens de avatar são distribuídos separadamente.
