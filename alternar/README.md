# BouncyOBS • Alternar movimentos

No OBS, abra **Ferramentas → BouncyOBS - Alternar Bouncy leve / Elástico**. Cada clique troca os dois modos em todas as fontes Image Reaction da coleção que tenham o par de filtros abaixo. O mesmo botão fica nas propriedades do filtro Elástico. O OBS salva o último modo selecionado com a coleção.

O complemento usa a DLL `bouncy-elastico.dll` ao lado do plugin BouncyOBS original. O botão em Ferramentas alterna os filtros configurados em conjunto. Não é preciso configurar teclas nem scripts.

A boca do modo Elástico acompanha também os níveis baixos de voz que movimentam o corpo. O ajuste preserva a abertura variável e o formato da versão A.

## Configuração de uma fonte adicional

1. Na fonte Image Reaction, mantenha o filtro ShaderFilter chamado **Bouncy leve** com margem superior de 22 px.
2. Adicione **BouncyOBS - Elástico** logo depois dele. Preserve esses dois nomes para que a troca funcione.
3. Nas propriedades do Elástico, selecione a fonte de áudio e ajuste o limiar de fala, se necessário. O valor inicial é −42 dB. Mantenha apenas um dos dois filtros de movimento ligado.

O filtro usa as variações de intensidade da voz para esticar e comprimir o avatar. O desenho da boca e a piscada foram ajustados para as imagens de 757 × 624 px desta coleção. Com outra resolução, o filtro preserva a expressão da imagem de entrada. Os resgates Rosto meme e Olhos saltados têm prioridade sobre o desenho do rosto.

## Compilação local

Testado com OBS Studio 33.0.3 x64 para Windows. Use o ambiente Python descrito no README principal e o código-fonte correspondente do OBS, incluindo `libobs` e `frontend/api`.

```powershell
python alternar/build.py C:\src\obs-studio-33.0.3
```

O resultado fica em `build/alternar/bouncy-elastico.dll`. Para instalar, feche o OBS e copie a DLL para `%ProgramData%\obs-studio\plugins\bouncy-elastico\bin\64bit\`. O instalador da versão 1.0.0 do plugin original não inclui este complemento.

Para remover, volte ao Bouncy leve, remova o filtro Elástico das três fontes, feche o OBS e retire a DLL do complemento.
