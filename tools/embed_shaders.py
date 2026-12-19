from pathlib import Path
src=Path(__file__).resolve().parents[1]/'src'
result='// Generated from psx.hlsl and effects.hlsl.\n'
for file,name in [('psx','kShader'),('effects','kEffects')]:
    text=(src/f'{file}.hlsl').read_text(encoding='utf-8')
    result+=f'static const char {name}[] = R"PSX(\n{text})PSX";\n'
(src/'shaders.inc').write_text(result,encoding='utf-8')
