#include "Rig.h"

namespace gsc
{
// Presets propios. "volumen" iguala la sonoridad entre ellos con la señal de prueba (ver tests/PresetTests.h).
const std::vector<std::pair<const char*, const char*>>& factoryPresets()
{
    static const std::vector<std::pair<const char*, const char*>> all {
    { "Cristal limpio", R"({"nombre":"Cristal limpio","grupo":"Limpio","volumen":-3.0,"bloques":[
      {"tipo":"compresor","valores":{"umbral":-30,"relacion":3,"nivel":4,"mezcla":70}},
      {"tipo":"amp","valores":{"voz":0,"ganancia":4,"graves":4.5,"medios":5,"agudos":6,"presencia":5.5,"master":5}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":3}},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":1.8,"mezcla":18}}]})" },
    { "Funk apretado", R"({"nombre":"Funk apretado","grupo":"Limpio","volumen":-1.3,"bpm":104,"bloques":[
      {"tipo":"compresor","valores":{"umbral":-34,"relacion":6,"ataque":3,"liberacion":90,"nivel":7}},
      {"tipo":"wah","activo":false,"valores":{"modo":1,"posicion":12,"sensibilidad":6,"resonancia":5}},
      {"tipo":"amp","valores":{"voz":0,"ganancia":3.2,"graves":3,"medios":6.5,"agudos":6.5,"presencia":6}},
      {"tipo":"cabina","valores":{"modelo":0,"micro":2,"corte_bajo":110}},
      {"tipo":"phaser","activo":false,"valores":{"velocidad":0.4,"profundidad":5,"mezcla":80}},
      {"tipo":"reverb","valores":{"tipo":0,"decaimiento":0.6,"mezcla":12}}]})" },
    { "Ambiente de alabanza", R"({"nombre":"Ambiente de alabanza","grupo":"Ambiente","volumen":-2.3,"bpm":72,"nombres_escena":["Verso","Coro","Puente"],"bloques":[
      {"tipo":"compresor","valores":{"umbral":-30,"relacion":3,"nivel":4,"mezcla":60}},
      {"tipo":"overdrive","escenas":[{"activo":false,"valores":{"drive":2.5,"tono":5,"nivel":2}},{"activo":true,"valores":{"drive":2.5,"tono":5,"nivel":2}},{"activo":true,"valores":{"drive":5,"tono":5.5,"nivel":3}}]},
      {"tipo":"amp","valores":{"voz":1,"ganancia":2.6,"graves":4.5,"medios":5,"agudos":5.5,"presencia":5}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":4}},
      {"tipo":"delay","escenas":[{"activo":true,"valores":{"modo":2,"figura":4,"repeticiones":38,"corte_alto":3600,"modulacion":3,"mezcla":26}}]},
      {"tipo":"reverb","escenas":[{"activo":true,"valores":{"tipo":2,"decaimiento":5.5,"predelay":25,"tono":4.5,"brillo":15,"mezcla":32}},null,{"activo":true,"valores":{"tipo":3,"decaimiento":8,"predelay":25,"tono":5,"brillo":35,"mezcla":38}}]}]})" },
    { "Corchea con puntillo", R"({"nombre":"Corchea con puntillo","grupo":"Ambiente","volumen":-9.6,"bpm":126,"bloques":[
      {"tipo":"compresor","valores":{"umbral":-28,"relacion":4,"nivel":5}},
      {"tipo":"overdrive","valores":{"drive":1.8,"tono":6,"nivel":1}},
      {"tipo":"amp","valores":{"voz":1,"ganancia":2.4,"graves":4,"medios":5,"agudos":6.5,"presencia":6}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":2}},
      {"tipo":"delay","valores":{"modo":0,"figura":4,"repeticiones":34,"corte_alto":6500,"modulacion":1.5,"mezcla":36}},
      {"tipo":"delay","valores":{"modo":1,"figura":3,"repeticiones":25,"corte_alto":3200,"mezcla":14}},
      {"tipo":"reverb","valores":{"tipo":2,"decaimiento":3.2,"mezcla":22}}]})" },
    { "Cielo abierto", R"({"nombre":"Cielo abierto","grupo":"Ambiente","volumen":-3.6,"bpm":70,"bloques":[
      {"tipo":"volumen","valores":{"posicion":100,"gradual":650}},
      {"tipo":"amp","valores":{"voz":0,"ganancia":4,"agudos":5,"presencia":4}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":5}},
      {"tipo":"chorus","valores":{"velocidad":0.35,"profundidad":4,"mezcla":35}},
      {"tipo":"delay","valores":{"modo":2,"figura":3,"repeticiones":55,"corte_alto":2800,"modulacion":4,"mezcla":38}},
      {"tipo":"reverb","valores":{"tipo":3,"decaimiento":12,"predelay":40,"brillo":60,"modulacion":5,"mezcla":58}}]})" },
    { "Blues al borde", R"({"nombre":"Blues al borde","grupo":"Crunch","volumen":-2.7,"bloques":[
      {"tipo":"overdrive","escenas":[{"activo":false,"valores":{"drive":3.5,"tono":5,"nivel":3,"cuerpo":3}},{"activo":true,"valores":{"drive":3.5,"tono":5,"nivel":3,"cuerpo":3}}]},
      {"tipo":"amp","valores":{"voz":1,"ganancia":4,"graves":5,"medios":6,"agudos":5,"presencia":4.5,"sag":6}},
      {"tipo":"cabina","valores":{"modelo":0,"micro":4}},
      {"tipo":"tremolo","activo":false,"valores":{"forma":2,"velocidad":4.2,"profundidad":50}},
      {"tipo":"reverb","valores":{"tipo":0,"decaimiento":1.2,"mezcla":20}}]})" },
    { "Crunch británico", R"({"nombre":"Crunch británico","grupo":"Crunch","volumen":-5.7,"bloques":[
      {"tipo":"boost","activo":false,"valores":{"ganancia":8,"graves":-2,"agudos":2}},
      {"tipo":"amp","valores":{"voz":2,"ganancia":4,"graves":4.5,"medios":7,"agudos":6,"presencia":6,"sag":4}},
      {"tipo":"cabina","valores":{"modelo":2,"micro":3}},
      {"tipo":"reverb","valores":{"tipo":0,"decaimiento":0.9,"mezcla":12}}]})" },
    { "Ritmo moderno", R"({"nombre":"Ritmo moderno","grupo":"Alta ganancia","volumen":-6.9,"bloques":[
      {"tipo":"overdrive","valores":{"drive":0.6,"tono":6.5,"nivel":5,"cuerpo":0}},
      {"tipo":"amp","valores":{"voz":3,"ganancia":5.5,"graves":5,"medios":4.5,"agudos":6,"presencia":6,"profundidad":6.5,"sag":2}},
      {"tipo":"cabina","valores":{"modelo":3,"micro":3,"corte_bajo":85,"corte_alto":9000}},
      {"tipo":"eq","valores":{"f2":420,"g2":-2.5,"f3":2400,"g3":1.5}}]})" },
    { "Solo cantado", R"({"nombre":"Solo cantado","grupo":"Alta ganancia","volumen":-4.9,"bpm":110,"bloques":[
      {"tipo":"overdrive","valores":{"drive":3,"tono":5.5,"nivel":4,"cuerpo":3}},
      {"tipo":"amp","valores":{"voz":2,"ganancia":7,"graves":4.5,"medios":7.5,"agudos":5.5,"presencia":5,"sag":6}},
      {"tipo":"cabina","valores":{"modelo":2,"micro":4,"corte_alto":8500}},
      {"tipo":"delay","valores":{"modo":1,"figura":3,"repeticiones":30,"corte_alto":3500,"mezcla":24}},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":2.4,"mezcla":20}}]})" },
    { "Fuzz con octava", R"({"nombre":"Fuzz con octava","grupo":"Alta ganancia","volumen":-8.0,"bloques":[
      {"tipo":"tono","valores":{"semitonos":-12,"mezcla":35}},
      {"tipo":"fuzz","valores":{"fuzz":7,"tono":4.5,"nivel":0}},
      {"tipo":"amp","valores":{"voz":0,"ganancia":4,"graves":5,"medios":7,"agudos":5}},
      {"tipo":"cabina","valores":{"modelo":2,"micro":4}},
      {"tipo":"reverb","valores":{"tipo":0,"decaimiento":0.8,"mezcla":10}}]})" },
    { "Bajo directo", R"({"nombre":"Bajo directo","grupo":"Bajo","volumen":-2.3,"bloques":[
      {"tipo":"compresor","valores":{"umbral":-30,"relacion":4,"ataque":18,"liberacion":160,"nivel":6}},
      {"tipo":"amp","valores":{"voz":0,"ganancia":4.5,"graves":6.5,"medios":6,"agudos":4,"profundidad":6.5}},
      {"tipo":"cabina","valores":{"modelo":3,"micro":5,"corte_bajo":35,"corte_alto":6000}},
      {"tipo":"eq","valores":{"f1":80,"g1":3,"f2":380,"g2":-3,"f3":900,"g3":2}}]})" },
    { "Lienzo para NAM", R"({"nombre":"Lienzo para NAM","grupo":"Captura","volumen":0,"bloques":[
      {"tipo":"nam"},
      {"tipo":"cabina","valores":{"modelo":2}},
      {"tipo":"eq"},
      {"tipo":"delay","activo":false},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":1.6,"mezcla":14}}]})" },
    { "Dos amplis en estéreo", R"({"nombre":"Dos amplis en estéreo","grupo":"Crunch","volumen":-2.3,"nombres_escena":["Ancho","Solo A","Empuje"],"bloques":[
      {"tipo":"compresor","valores":{"umbral":-28,"relacion":3,"nivel":3,"mezcla":60}},
      {"tipo":"separar"},
      {"tipo":"amp","valores":{"voz":1,"ganancia":3.4,"graves":4.5,"medios":5.5,"agudos":6,"presencia":5.5}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":3}},
      {"tipo":"overdrive","camino":"B","escenas":[{"activo":false,"valores":{"drive":3,"tono":5.5,"nivel":3}},null,{"activo":true,"valores":{"drive":3,"tono":5.5,"nivel":3}}]},
      {"tipo":"amp","camino":"B","valores":{"voz":2,"ganancia":4.2,"graves":4.5,"medios":7,"agudos":5.5,"presencia":5.5}},
      {"tipo":"cabina","camino":"B","valores":{"modelo":2,"micro":3}},
      {"tipo":"unir","escenas":[{"activo":true,"valores":{"pan_a":-65,"pan_b":65,"nivel_b":-2}},{"activo":false,"valores":{"pan_a":-65,"pan_b":65,"nivel_b":-2}},{"activo":true,"valores":{"pan_a":-65,"pan_b":65,"nivel_b":0}}]},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":1.6,"mezcla":16}}]})" },
    { "Colchón sostenido", R"({"nombre":"Colchón sostenido","grupo":"Ambiente","volumen":-2.7,"bpm":68,"nombres_escena":["Limpio","Con cuerpo"],"bloques":[
      {"tipo":"compresor","valores":{"umbral":-30,"relacion":3,"nivel":4,"mezcla":60}},
      {"tipo":"overdrive","escenas":[{"activo":false,"valores":{"drive":2.5,"tono":5,"nivel":2}},{"activo":true,"valores":{"drive":2.5,"tono":5,"nivel":2}}]},
      {"tipo":"amp","valores":{"voz":0,"ganancia":3.8,"graves":4.5,"medios":5,"agudos":5.5,"presencia":5}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":4}},
      {"tipo":"sostener","valores":{"nivel":-6,"entrada":600,"caida":4,"tono":4,"movimiento":5}},
      {"tipo":"delay","valores":{"modo":2,"figura":4,"repeticiones":35,"corte_alto":3600,"modulacion":3,"mezcla":22}},
      {"tipo":"reverb","valores":{"tipo":2,"decaimiento":4.5,"predelay":20,"tono":4.5,"mezcla":28}}]})" },
    { "Altavoz giratorio", R"({"nombre":"Altavoz giratorio","grupo":"Limpio","volumen":-6.5,"bloques":[
      {"tipo":"compresor","valores":{"umbral":-30,"relacion":3,"nivel":4}},
      {"tipo":"amp","valores":{"voz":1,"ganancia":3.4,"graves":5,"medios":6,"agudos":5,"presencia":4.5}},
      {"tipo":"cabina","valores":{"modelo":0,"micro":4}},
      {"tipo":"rotatorio","valores":{"velocidad":1,"inercia":4,"profundidad":7,"saturacion":3}},
      {"tipo":"reverb","valores":{"tipo":0,"decaimiento":1.1,"mezcla":16}}]})" },
    { "Bajo en dos bandas", R"({"nombre":"Bajo en dos bandas","grupo":"Bajo","volumen":-1.2,"nombres_escena":["Con filo","Limpio"],"bloques":[
      {"tipo":"separar","valores":{"modo":1,"corte":220}},
      {"tipo":"compresor","valores":{"umbral":-32,"relacion":5,"ataque":20,"liberacion":180,"nivel":6}},
      {"tipo":"distorsion","camino":"B","escenas":[{"activo":true,"valores":{"drive":3.5,"tono":4.5,"nivel":-2}},{"activo":false,"valores":{"drive":3.5,"tono":4.5,"nivel":-2}}]},
      {"tipo":"amp","camino":"B","valores":{"voz":2,"ganancia":3.5,"graves":4,"medios":6.5,"agudos":4.5}},
      {"tipo":"unir","valores":{"nivel_a":8,"nivel_b":2}},
      {"tipo":"cabina","valores":{"modelo":3,"micro":5,"corte_bajo":35,"corte_alto":6500}}]})" },
    { "Plexi con aire", R"({"nombre":"Plexi con aire","grupo":"Crunch","volumen":-6.0,"nombres_escena":["Ritmo","Solo"],"bloques":[
      {"tipo":"boost","escenas":[{"activo":false,"valores":{"modelo":2,"ganancia":7}},{"activo":true,"valores":{"modelo":2,"ganancia":7}}]},
      {"tipo":"amp","valores":{"voz":7,"ganancia":5.5,"graves":4,"medios":6.5,"agudos":6,"presencia":5.5,"master":6,"sag":5}},
      {"tipo":"cabina","valores":{"modelo":2,"micro":3,"tipo_micro":5,"sala":4}},
      {"tipo":"delay","escenas":[{"activo":false,"valores":{"modo":1,"tiempo":340,"repeticiones":22,"mezcla":20}},{"activo":true,"valores":{"modo":1,"tiempo":340,"repeticiones":22,"mezcla":20}}]},
      {"tipo":"reverb","valores":{"tipo":5,"decaimiento":1.3,"mezcla":14}}]})" },
    { "Paño y resorte", R"({"nombre":"Paño y resorte","grupo":"Crunch","volumen":-7.6,"bloques":[
      {"tipo":"overdrive","activo":false,"valores":{"modelo":1,"drive":3.5,"tono":5,"nivel":2}},
      {"tipo":"amp","valores":{"voz":4,"ganancia":5,"graves":4,"medios":5.5,"agudos":6,"sag":7}},
      {"tipo":"cabina","valores":{"modelo":10,"micro":3,"tipo_micro":1,"sala":3}},
      {"tipo":"tremolo","activo":false,"valores":{"forma":4,"velocidad":5,"profundidad":50}},
      {"tipo":"reverb","valores":{"tipo":4,"decaimiento":2.4,"tono":5,"mezcla":20}}]})" },
    { "Hielo de los ochenta", R"({"nombre":"Hielo de los ochenta","grupo":"Limpio","volumen":-3.7,"bpm":112,"bloques":[
      {"tipo":"compresor","valores":{"modelo":1,"umbral":-32,"relacion":5,"nivel":5}},
      {"tipo":"amp","valores":{"voz":6,"ganancia":5,"graves":5,"medios":5,"agudos":6}},
      {"tipo":"cabina","valores":{"modelo":6,"micro":3,"tipo_micro":4,"sala":2}},
      {"tipo":"chorus","valores":{"modelo":0,"velocidad":0.6,"profundidad":5,"ancho":100,"mezcla":50}},
      {"tipo":"delay","valores":{"modo":0,"figura":4,"repeticiones":25,"corte_alto":7000,"mezcla":16}},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":2,"mezcla":18}}]})" },
    { "Medio millón", R"({"nombre":"Medio millón","grupo":"Alta ganancia","volumen":-6.4,"bloques":[
      {"tipo":"overdrive","valores":{"modelo":8,"drive":1,"tono":6,"nivel":5}},
      {"tipo":"amp","valores":{"voz":13,"ganancia":5,"graves":5.5,"medios":4.5,"agudos":6,"presencia":6,"profundidad":6,"sag":2}},
      {"tipo":"puerta","valores":{"modelo":1,"umbral":-46,"liberacion":90}},
      {"tipo":"cabina","valores":{"modelo":3,"micro":3,"tipo_micro":0,"sala":1,"corte_bajo":80,"corte_alto":9500}}]})" },
    { "Metal en V", R"({"nombre":"Metal en V","grupo":"Alta ganancia","volumen":-5.8,"nombres_escena":["Ritmo","Solo"],"bloques":[
      {"tipo":"amp","valores":{"voz":12,"ganancia":6.5,"graves":2,"medios":4.5,"agudos":7,"presencia":5.5,"profundidad":5.5,"sag":3}},
      {"tipo":"eq5","valores":{"b1":4,"b2":1,"b3":-7,"b4":2.5,"b5":4}},
      {"tipo":"puerta","valores":{"modelo":0,"umbral":-45,"liberacion":100}},
      {"tipo":"cabina","valores":{"modelo":3,"micro":4,"tipo_micro":2,"sala":1,"corte_bajo":80}},
      {"tipo":"delay","escenas":[{"activo":false,"valores":{"modo":4,"tiempo":420,"repeticiones":30,"mezcla":24}},{"activo":true,"valores":{"modo":4,"tiempo":420,"repeticiones":30,"mezcla":24}}]},
      {"tipo":"reverb","escenas":[{"activo":false,"valores":{"tipo":1,"decaimiento":1.8,"mezcla":16}},{"activo":true,"valores":{"tipo":1,"decaimiento":1.8,"mezcla":16}}]}]})" },
    { "Terciopelo en solo", R"({"nombre":"Terciopelo en solo","grupo":"Alta ganancia","volumen":-8.1,"bpm":92,"bloques":[
      {"tipo":"overdrive","activo":false,"valores":{"modelo":1,"drive":3,"tono":5,"nivel":3}},
      {"tipo":"amp","valores":{"voz":11,"ganancia":6.5,"graves":4.5,"medios":7,"agudos":5,"presencia":4.5,"sag":6}},
      {"tipo":"cabina","valores":{"modelo":9,"micro":3,"tipo_micro":5,"sala":3}},
      {"tipo":"delay","valores":{"modo":3,"figura":3,"repeticiones":28,"mezcla":20}},
      {"tipo":"reverb","valores":{"tipo":2,"decaimiento":2.6,"mezcla":18}}]})" },
    { "Nube infinita", R"({"nombre":"Nube infinita","grupo":"Ambiente","volumen":-6.7,"bpm":66,"nombres_escena":["Nube","Crece"],"bloques":[
      {"tipo":"compresor","valores":{"modelo":2,"umbral":-30,"relacion":3,"nivel":4}},
      {"tipo":"overdrive","escenas":[{"activo":false,"valores":{"modelo":7,"drive":4,"nivel":1}},{"activo":true,"valores":{"modelo":7,"drive":4,"nivel":1}}]},
      {"tipo":"amp","valores":{"voz":10,"ganancia":2.8,"graves":4.5,"medios":5,"agudos":5.5}},
      {"tipo":"cabina","valores":{"modelo":1,"micro":4,"tipo_micro":3,"sala":3}},
      {"tipo":"delay","valores":{"modo":5,"figura":3,"repeticiones":45,"corte_alto":4200,"mezcla":28}},
      {"tipo":"reverb","valores":{"tipo":6,"decaimiento":9,"predelay":20,"tono":4.5,"brillo":20,"modulacion":5,"mezcla":44}}]})" },
    { "Bajo de estadio", R"({"nombre":"Bajo de estadio","grupo":"Bajo","volumen":-7.1,"bloques":[
      {"tipo":"compresor","valores":{"modelo":3,"umbral":-30,"relacion":4,"ataque":12,"liberacion":140,"nivel":5}},
      {"tipo":"amp","valores":{"voz":19,"ganancia":5.5,"graves":6,"medios":6,"agudos":5,"profundidad":6}},
      {"tipo":"cabina","valores":{"modelo":11,"micro":4,"tipo_micro":2,"sala":1,"corte_bajo":35,"corte_alto":7000}},
      {"tipo":"eqpultec","valores":{"grave_frec":2,"grave_sube":4,"grave_baja":3,"valvulas":3}}]})" },
    { "Autopista de fuzz", R"({"nombre":"Autopista de fuzz","grupo":"Alta ganancia","volumen":-9.5,"bloques":[
      {"tipo":"phaser","activo":false,"valores":{"modelo":2,"velocidad":1.1,"profundidad":7}},
      {"tipo":"fuzz","valores":{"modelo":2,"fuzz":7,"tono":5,"nivel":-2}},
      {"tipo":"amp","valores":{"voz":8,"ganancia":4.5,"graves":4.5,"medios":6.5,"agudos":5.5}},
      {"tipo":"cabina","valores":{"modelo":8,"micro":3,"sala":4}},
      {"tipo":"delay","valores":{"modo":6,"tiempo":600,"repeticiones":30,"mezcla":18}},
      {"tipo":"reverb","valores":{"tipo":1,"decaimiento":1.6,"mezcla":12}}]})" },
    };
    return all;
}
} // namespace gsc
