#include "Blocks.h"
#include "Shape.h"
#include "Trims.h"

// Amplificadores calculados. Lo que los separa de una distorsión con ecualizador:
//  · cada triodo carga su condensador de acoplo cuando la rejilla conduce, así que tocar fuerte desplaza el punto de trabajo y luego se recupera;
//  · la potencia es un contrafase en clase AB con cruce, y al pedirle corriente la fuente cede: baja el techo, no solo el volumen;
//  · el transformador satura los graves y el altavoz, como carga, levanta su resonancia y los agudos. Menos cuanta más realimentación tiene el ampli.
// Los valores de los controles de tono son los de los esquemas públicos; el resto está ajustado a mano. No son capturas.
namespace gsc
{
namespace
{
struct Voice
{
    int stages;                          // triodos antes de la potencia
    std::array<float, 4> gain, bias;     // ganancia de entrada y asimetría de cada uno
    std::array<float, 4> hp, lp;         // acoplos y capacidad de Miller, en Hz
    float bright;                        // condensador de brillo de la perilla de ganancia
    float cathHz, cathDb;                // cátodo del primer triodo: agudos que gana por encima de esa frecuencia
    int stackAfter;                      // el control de tonos va después de esta etapa
    ToneStack::Parts stack;              // r1 = 0: tono activo, plano con todo al 5
    float makeup;
    float power, cross, sag, sagMs, feedback;       // empuje de la etapa final, polarización, cuánto cede la fuente y realimentación
    float presenceHz, depthHz;
    bool solid = false;                  // transistores: sin memoria y con esquina dura
};
constexpr ToneStack::Parts active { 0, 0, 0, 0, 0, 0, 0 };

const std::array<Voice, 20> voices { {
    // Cristal
    { 2, { 1.5f, 6.0f, 1, 1 }, { 0.14f, 0.20f, 0, 0 }, { 28, 45, 1, 1 }, { 15000, 12000, 1, 1 }, 0.55f, 60, 0.0f, 1,
      { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 }, 5.2f, 1.15f, 0.10f, 0.5f, 60, 0.80f, 3400, 90 },
    // Campana: sin realimentación y polarizado por cátodo, rompe pronto y brilla
    { 2, { 3.6f, 13.0f, 1, 1 }, { 0.22f, 0.34f, 0, 0 }, { 45, 95, 1, 1 }, { 16000, 13000, 1, 1 }, 0.45f, 130, 2.0f, 1,
      { 1e6, 1e6, 10e3, 100e3, 50e-12, 22e-9, 22e-9 }, 4.6f, 1.7f, 0.05f, 1.0f, 45, 0.05f, 4200, 100 },
    // Británico
    { 3, { 3.4f, 9.0f, 5.0f, 1 }, { 0.20f, 0.42f, 0.18f, 0 }, { 60, 130, 90, 1 }, { 15000, 9500, 11000, 1 }, 0.5f, 140, 5.0f, 3,
      { 220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9 }, 3.2f, 1.6f, 0.22f, 0.7f, 38, 0.45f, 3300, 105 },
    // Moderno
    { 4, { 4.0f, 11.0f, 7.0f, 4.0f }, { 0.18f, 0.40f, 0.28f, 0.15f }, { 90, 190, 110, 60 }, { 13000, 8000, 7500, 9500 }, 0.35f, 110, 3.0f, 4,
      { 250e3, 1e6, 25e3, 47e3, 500e-12, 22e-9, 22e-9 }, 3.4f, 1.3f, 0.20f, 0.6f, 26, 0.20f, 3000, 90 },
    // Paño: dos etapas, sin control de tonos pasivo y una potencia que se rinde enseguida
    { 2, { 3.2f, 7.5f, 1, 1 }, { 0.24f, 0.30f, 0, 0 }, { 18, 28, 1, 1 }, { 9000, 8000, 1, 1 }, 0.20f, 60, 0.0f, 1,
      active, 1.0f, 2.7f, 0.04f, 1.7f, 95, 0.0f, 2800, 95 },
    // Sureño
    { 2, { 3.1f, 8.0f, 1, 1 }, { 0.20f, 0.32f, 0, 0 }, { 28, 40, 1, 1 }, { 13000, 10500, 1, 1 }, 0.40f, 80, 1.0f, 2,
      { 250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9 }, 3.4f, 1.9f, 0.14f, 1.1f, 60, 0.40f, 3300, 95 },
    // Hielo: transistores, limpio hasta el final
    { 2, { 1.2f, 2.6f, 1, 1 }, { 0, 0, 0, 0 }, { 20, 24, 1, 1 }, { 18000, 17000, 1, 1 }, 0.35f, 60, 0.0f, 1,
      { 250e3, 250e3, 10e3, 100e3, 330e-12, 100e-9, 47e-9 }, 5.0f, 0.75f, 0, 0, 40, 1.0f, 4500, 85, true },
    // Plexi: poca ganancia de previo y casi todo en la potencia
    { 2, { 3.3f, 8.5f, 1, 1 }, { 0.20f, 0.36f, 0, 0 }, { 45, 75, 1, 1 }, { 15000, 11000, 1, 1 }, 0.60f, 150, 4.0f, 2,
      { 220e3, 1e6, 25e3, 33e3, 500e-12, 22e-9, 22e-9 }, 3.4f, 2.6f, 0.16f, 1.0f, 48, 0.35f, 3200, 100 },
    // Torre: enorme margen y fuente firme
    { 3, { 2.3f, 5.2f, 1.7f, 1 }, { 0.14f, 0.24f, 0.10f, 0 }, { 30, 40, 40, 1 }, { 16000, 13000, 13000, 1 }, 0.50f, 80, 1.0f, 2,
      { 220e3, 470e3, 100e3, 100e3, 220e-12, 47e-9, 22e-9 }, 2.7f, 1.35f, 0.10f, 0.25f, 50, 0.75f, 3600, 85 },
    // Naranja: medios gruesos y agudos redondos
    { 3, { 3.6f, 9.5f, 5.5f, 1 }, { 0.22f, 0.40f, 0.24f, 0 }, { 45, 95, 65, 1 }, { 10000, 7000, 7500, 1 }, 0.25f, 100, 2.0f, 3,
      { 220e3, 470e3, 25e3, 56e3, 470e-12, 22e-9, 22e-9 }, 3.3f, 1.8f, 0.12f, 1.0f, 50, 0.20f, 2700, 100 },
    // Boutique
    { 2, { 4.0f, 9.5f, 1, 1 }, { 0.20f, 0.30f, 0, 0 }, { 35, 60, 1, 1 }, { 15000, 12500, 1, 1 }, 0.40f, 100, 1.5f, 1,
      { 1e6, 1e6, 10e3, 100e3, 60e-12, 22e-9, 22e-9 }, 4.6f, 1.9f, 0.04f, 0.8f, 55, 0.05f, 3900, 95 },
    // Terciopelo: tono antes de las etapas que saturan, compresión larga
    { 3, { 2.8f, 7.0f, 5.0f, 1 }, { 0.16f, 0.30f, 0.26f, 0 }, { 30, 70, 85, 1 }, { 12000, 7500, 7000, 1 }, 0.35f, 80, 1.0f, 1,
      { 250e3, 250e3, 100e3, 150e3, 330e-12, 50e-9, 20e-9 }, 3.4f, 1.35f, 0.10f, 0.8f, 55, 0.55f, 3000, 90 },
    // Bisturí: tono al principio, así los graves llegan cortados a la saturación
    { 4, { 3.0f, 8.5f, 8.0f, 4.2f }, { 0.18f, 0.32f, 0.30f, 0.16f }, { 50, 170, 190, 120 }, { 13000, 9000, 8000, 8500 }, 0.45f, 110, 2.0f, 1,
      { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 }, 5.0f, 1.35f, 0.14f, 0.5f, 32, 0.50f, 3200, 85 },
    // Martillo
    { 4, { 4.2f, 12.0f, 8.0f, 4.6f }, { 0.20f, 0.42f, 0.32f, 0.18f }, { 85, 180, 120, 80 }, { 12500, 8500, 7800, 8500 }, 0.40f, 120, 4.0f, 4,
      { 250e3, 1e6, 20e3, 47e3, 470e-12, 22e-9, 22e-9 }, 3.4f, 1.35f, 0.30f, 0.5f, 28, 0.15f, 3300, 95 },
    // Solista
    { 4, { 3.8f, 10.5f, 6.5f, 3.6f }, { 0.18f, 0.40f, 0.26f, 0.14f }, { 75, 150, 95, 60 }, { 13500, 9000, 8500, 9500 }, 0.45f, 130, 4.0f, 4,
      { 250e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9 }, 3.3f, 1.45f, 0.18f, 0.6f, 36, 0.35f, 3300, 95 },
    // Melenudo
    { 4, { 3.6f, 9.5f, 6.5f, 3.0f }, { 0.20f, 0.42f, 0.24f, 0.12f }, { 70, 140, 95, 60 }, { 14000, 9500, 9000, 10000 }, 0.45f, 150, 5.0f, 4,
      { 250e3, 1e6, 25e3, 33e3, 500e-12, 22e-9, 22e-9 }, 3.2f, 1.6f, 0.18f, 0.7f, 36, 0.35f, 3400, 105 },
    // Rubí
    { 4, { 3.5f, 9.0f, 6.0f, 2.8f }, { 0.18f, 0.34f, 0.24f, 0.12f }, { 60, 115, 80, 50 }, { 12000, 8000, 7500, 8500 }, 0.35f, 110, 3.0f, 4,
      { 250e3, 1e6, 25e3, 39e3, 390e-12, 22e-9, 22e-9 }, 3.3f, 1.5f, 0.14f, 0.7f, 42, 0.40f, 3000, 95 },
    // Muralla
    { 4, { 4.0f, 11.0f, 7.5f, 4.2f }, { 0.16f, 0.34f, 0.28f, 0.16f }, { 95, 210, 140, 70 }, { 12500, 8000, 7200, 8000 }, 0.30f, 100, 3.0f, 4,
      { 250e3, 1e6, 50e3, 47e3, 330e-12, 22e-9, 22e-9 }, 2.9f, 1.25f, 0.22f, 0.35f, 24, 0.45f, 2900, 85 },
    // Relámpago
    { 4, { 4.2f, 12.0f, 8.5f, 4.8f }, { 0.16f, 0.36f, 0.30f, 0.18f }, { 100, 230, 160, 90 }, { 14000, 9500, 8500, 9000 }, 0.40f, 120, 4.0f, 4,
      { 250e3, 1e6, 20e3, 47e3, 330e-12, 47e-9, 22e-9 }, 3.6f, 1.25f, 0.24f, 0.35f, 22, 0.40f, 3600, 80 },
    // Gigante: bajo
    { 3, { 2.0f, 5.0f, 1.8f, 1 }, { 0.16f, 0.26f, 0.14f, 0 }, { 14, 18, 18, 1 }, { 9500, 8500, 8500, 1 }, 0.25f, 60, 0.0f, 1,
      active, 1.0f, 1.9f, 0.12f, 0.6f, 70, 0.55f, 2500, 60 },
} };

class Amp final : public Block
{
public:
    using Block::Block;
private:
    enum { pVoice, pGain, pBass, pMid, pTreble, pPresence, pDepth, pMaster, pSag, pLevel };
    void doPrepare() override { os.prepare (chunk()); hi = sr * 4; }
    void clearShape() noexcept
    {
        stack.reset(); for (auto* f : { &presence, &depth, &dc, &bass, &middle, &treble, &cone, &air }) f->reset(); supply.reset(); brightLp.reset(); cath.reset(); core.reset(); up.reset(); down.reset();
        for (size_t i = 0; i < 4; ++i) { hp[i].reset(); lp[i].reset(); tube[i].reset(); hard[i].reset(); charge[i].reset(); }
        // Las válvulas arrancan ya en su punto de reposo; si no, el primer instante daría un golpe.
        const auto& a = voice(); for (size_t i = 0; i < 4; ++i) tube[i] (a.bias[i]); if (! a.solid) { up (a.cross); down (-a.cross); }
    }
    void doReset() noexcept override
    {
        os.reset(); clearShape(); shown = (int) v[pVoice];
        gain.snap (gainPot()); master.snap (masterPot()); level.snap (levelGain());
    }
    const Voice& voice() const noexcept { return voices[(size_t) std::clamp ((int) v[pVoice], 0, (int) voices.size() - 1)]; }
    float levelGain() const noexcept { return dbToGain (v[pLevel] + trims::amp[(size_t) std::clamp ((int) v[pVoice], 0, (int) voices.size() - 1)]); }
    float gainPot() const noexcept { const float t = v[pGain] * 0.1f; return 0.012f + 0.988f * std::pow (t, 2.4f); }
    float masterPot() const noexcept { const float t = v[pMaster] * 0.1f; return 0.02f + 2.2f * t * t; }
    void update() noexcept override
    {
        const auto& a = voice(); if ((int) v[pVoice] != shown) { shown = (int) v[pVoice]; clearShape(); level.snap (levelGain()); }
        for (size_t i = 0; i < 4; ++i) { hp[i].set (a.hp[i], hi); lp[i].set (a.lp[i], hi); charge[i].set (0.9, 38, hi); }
        const auto keep = [] (Biquad& f, const Biquad& to) { f.b0 = to.b0; f.b1 = to.b1; f.b2 = to.b2; f.a1 = to.a1; f.a2 = to.a2; }; Biquad b;
        if (a.stack.r1 > 0)
        {
            const auto taper = [] (float x) { return std::pow (std::clamp ((double) x * 0.1, 0.0, 1.0), 2.0) * 0.99 + 0.005; };
            stack.set (a.stack, std::clamp (v[pTreble] * 0.1, 0.02, 0.98), std::clamp (v[pMid] * 0.1, 0.02, 0.98), taper (v[pBass]), hi);
        }
        else
        {
            b.lowShelf (130, (v[pBass] - 5.0) * 2.4, hi); keep (bass, b); b.peak (600, 0.6, (v[pMid] - 5.0) * 2.2, hi); keep (middle, b); b.highShelf (2100, (v[pTreble] - 5.0) * 2.4, hi); keep (treble, b);
        }
        b.highShelf (a.presenceHz, (v[pPresence] - 5.0) * 1.5, hi, 0.6); keep (presence, b); b.lowShelf (a.depthHz, (v[pDepth] - 5.0) * 1.4, hi, 0.9); keep (depth, b);
        // Un ampli sin realimentación no controla al altavoz: suena más su resonancia y se abren los agudos.
        const double loose = 1.0 - a.feedback; b.peak (92, 1.1, 1.0 + 3.6 * loose, sr); keep (cone, b); b.highShelf (3000, 0.5 + 3.4 * loose, sr, 0.5); keep (air, b);
        brightLp.set (1400, hi); cath.set (a.cathHz, hi); core.set (85, sr); dc.highpass (24, 0.707, sr); supply.set (3.0, a.sagMs * 4.0, hi);
    }
    void process (Signal& s) noexcept override
    {
        s.toMono();
        const auto& a = voice(); const float cede = v[pSag] * 0.16f * a.sag, cath1 = dbToGain (a.cathDb) - 1.0f; const bool passive = a.stack.r1 > 0;
        std::array<float, 4> still {}; for (size_t k = 0; k < 4; ++k) still[k] = (float) TubeClip::f (a.bias[k]);
        const float slope = std::pow (1.0f + a.cross * a.cross, 1.5f) * 0.5f;       // el cruce quita algo de ganancia a lo suave: solo se nota cuando la fuente cede
        os.run (s.L, s.n, [&] (float* x, int n)
        {
            const float m0 = master.current, mStep = (masterPot() - m0) / (float) n;
            master.current = masterPot();
            gain.run (gainPot(), n, [&] (int i, float pot)
            {
                float y = x[i];
                for (int st = 0; st < a.stages; ++st)
                {
                    const auto k = (size_t) st;
                    y = hp[k].hp (y) * a.gain[k];
                    if (st == 1)
                    {
                        const float dark = brightLp.lp (y);
                        y = dark * pot + (y - dark) * (pot + a.bright * std::sqrt (pot) * (1.0f - pot));
                    }
                    if (a.solid) y = hard[k] (y, 0.25);
                    else
                    {
                        const float load = std::min (2.5f, charge[k] (std::max (0.0f, y - 0.9f)));      // la rejilla conduce y el condensador se carga
                        y = tube[k] (y + a.bias[k] - 0.42f * load) - still[k];
                    }
                    if (st == 0 && cath1 > 0) y += cath1 * (y - cath.lp (y));
                    y = lp[k].lp (y);
                    if (st + 1 == a.stackAfter) y = passive ? stack (y) * a.makeup : treble (middle (bass (y)));
                }
                y = depth (presence (y)) * (m0 + mStep * (float) i) * a.power;
                if (a.solid) { x[i] = up (y); return; }
                const float drop = supply (std::abs (y)), roof = 1.0f / (1.0f + cede * std::min (drop, 3.0f)), cross = a.cross + 0.22f * cede * std::min (drop, 2.0f), u = y / roof;
                x[i] = roof * slope * (up (u + cross) + down (u - cross));
            });
        });
        level.run (levelGain(), s.n, [&] (int i, float g)
        {
            float y = s.L[i]; if (! a.solid) { const float low = core.lp (y); y += 1.1f * SoftClip::at (low / 1.1f) - low; }       // el hierro del transformador redondea los graves fuertes
            s.L[i] = dc (air (cone (y))) * g;
        });
        s.copyLeft();
    }

    Oversampled4 os;
    double hi = 192000; int shown = 0;
    std::array<OnePole, 4> hp, lp; std::array<TubeClip, 4> tube; std::array<KneeClip, 4> hard; std::array<Envelope, 4> charge; SoftClip up, down;
    OnePole brightLp, cath, core; ToneStack stack; Biquad presence, depth, dc, bass, middle, treble, cone, air; Envelope supply;
    Ramp gain, master, level;
};
} // namespace

std::vector<BlockType> ampBlocks()
{
    return {
        withModels ({ "amp", "Amplificador", "Amp", "Amplificador calculado a partir de su circuito. No es una captura.", Group::amp, FileKind::none,
          { { "voz", "Modelo", 0, 3, 0, Unit::choice, 0, {} },
            { "ganancia", "Ganancia", 0, 10, 5 }, { "graves", "Graves", 0, 10, 5 }, { "medios", "Medios", 0, 10, 5 },
            { "agudos", "Agudos", 0, 10, 5 }, { "presencia", "Presencia", 0, 10, 5 }, { "profundidad", "Profundidad", 0, 10, 5 },
            { "master", "Máster", 0, 10, 5 }, { "sag", "Compresión", 0, 10, 4 }, { "nivel", "Nivel", -20, 12, 0, Unit::dB } },
          maker<Amp>() },
          { { "Cristal", "Fender", "Twin Reverb (1965)", "Limpio con mucho margen y medios recogidos.", 0xff8d9399, 0xffbfe4ff },
            { "Campana", "Vox", "AC30 Top Boost", "Campanas arriba; rompe pronto y con dulzura.", 0xff7a3b2b, 0xffffa35c },
            { "Británico", "Marshall", "JCM800 2203", "El rock de los ochenta: medios al frente.", 0xffb58f3e, 0xffffc861 },
            { "Moderno", "Mesa/Boogie", "Dual Rectifier", "Muro de graves y golpe seco.", 0xff3b3f45, 0xffff6b4a },
            { "Paño", "Fender", "Tweed Deluxe 5E3 (1957)", "Pequeño y caliente; al subirlo se deshace.", 0xffb08a4a, 0xffffc46b },
            { "Sureño", "Fender", "Bassman 5F6-A (1959)", "El abuelo de los ingleses: blues con cuerpo.", 0xffa57f45, 0xffffb95a },
            { "Hielo", "Roland", "JC-120 Jazz Chorus", "Transistores: limpio cristalino a cualquier volumen.", 0xff5e666e, 0xffa9d8ff },
            { "Plexi", "Marshall", "1959 Super Lead (1968)", "Crunch abierto que nace en la etapa final.", 0xffc29a45, 0xffffcf6a },
            { "Torre", "Hiwatt", "DR103 Custom 100", "Limpio enorme y firme, para apilar pedales.", 0xff2c2f35, 0xffd7dde6 },
            { "Naranja", "Orange", "Rockerverb 100", "Medios gruesos y agudos redondos.", 0xffc9642a, 0xffff9550 },
            { "Boutique", "Matchless", "DC-30", "Campanas con más cuerpo y aire.", 0xff4b5a49, 0xffd8f0b0 },
            { "Terciopelo", "Dumble", "Overdrive Special", "Solos cantados, compresión suave.", 0xff6b5a48, 0xffffcf9a },
            { "Bisturí", "Mesa/Boogie", "Mark IIC+", "Graves cortados y ataque líquido. Va muy bien con el gráfico de 5 bandas.", 0xff4a4036, 0xffffb27a },
            { "Martillo", "Peavey", "5150 (1992)", "Ganancia salvaje y graves apretados.", 0xff2d2f33, 0xffff5a4a },
            { "Solista", "Soldano", "SLO-100", "Alta ganancia que sigue siendo musical.", 0xff5a5f8c, 0xffb7a9ff },
            { "Melenudo", "Friedman", "BE-100", "Inglés modificado, con pegada.", 0xff34302a, 0xffffc27a },
            { "Rubí", "Bogner", "Ecstasy 101B", "Saturación oscura y sedosa.", 0xff5b2430, 0xffff7f95 },
            { "Muralla", "Diezel", "VH4", "Densa, seca y definida.", 0xff40454d, 0xff8fd0ff },
            { "Relámpago", "ENGL", "Powerball", "Filo y precisión para afinaciones bajas.", 0xff4c525a, 0xff7ff0ff },
            { "Gigante", "Ampeg", "SVT (1969)", "Válvulas para bajo.", 0xff3f5b73, 0xff8cc8ff } }, "voz", "Modelo"),
    };
}
} // namespace gsc
