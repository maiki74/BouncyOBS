// SPDX-License-Identifier: GPL-2.0-or-later
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/platform.h>
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include "elastic.h"

OBS_DECLARE_MODULE()
#define ELASTIC_ID "bouncy_elastic_filter"
#define LIGHT "Bouncy leve"
#define ELASTIC "BouncyOBS - Elástico"
#define BUTTON "BouncyOBS - Alternar Bouncy leve / Elástico"

struct motion {
    obs_source_t *self;
    obs_volmeter_t *meter;
    obs_weak_source_t *mic;
    char *uuid;
    gs_effect_t *effect;
    _Atomic float rms, peak_db;
    float quiet, transient;
    _Atomic uint64_t last;
    float fast, slow, delay, strain, mouth, clock, retry, threshold;
    bool custom_face;
};

static float clamp01(float x) { return fmaxf(0, fminf(1, x)); }
static float smooth(float x) { x=clamp01(x); return x*x*(3-2*x); }
static float follow(float from, float to, float dt, float seconds)
{
    return from + (to-from)*(1-expf(-dt/seconds));
}

static void levels(void *ptr, const float *mag, const float *peak, const float *input)
{
    struct motion *m=ptr;
    float db=-100, top=-100;
    for (int i=0;i<MAX_AUDIO_CHANNELS;i++) {
        db=fmaxf(db,mag[i]);
        top=fmaxf(top,peak[i]);
    }
    atomic_store(&m->rms,db);
    atomic_store(&m->last,os_gettime_ns());
    float prev=atomic_load(&m->peak_db);
    while (top>prev && !atomic_compare_exchange_weak(&m->peak_db,&prev,top)) {}
}

static void attach(struct motion *m)
{
    obs_volmeter_detach_source(m->meter);
    obs_weak_source_release(m->mic);
    m->mic=NULL;
    atomic_store(&m->last,0);
    atomic_store(&m->peak_db,-100);
    m->quiet=.1f;
    m->transient=0;
    if (!m->uuid || !*m->uuid) return;
    obs_source_t *src=obs_get_source_by_uuid(m->uuid);
    if (src && obs_volmeter_attach_source(m->meter,src)) m->mic=obs_source_get_weak_source(src);
    obs_source_release(src);
}

static void update(void *ptr, obs_data_t *settings)
{
    struct motion *m=ptr;
    const char *uuid=obs_data_get_string(settings,"mic_uuid");
    if (!m->uuid || strcmp(m->uuid,uuid)) {
        bfree(m->uuid);
        m->uuid=bstrdup(uuid);
        attach(m);
    }
    m->threshold=(float)obs_data_get_double(settings,"threshold");
}

static void destroy(void *ptr)
{
    struct motion *m=ptr;
    if (m->meter) {
        obs_volmeter_remove_callback(m->meter,levels,m);
        obs_volmeter_destroy(m->meter);
    }
    obs_weak_source_release(m->mic);
    obs_enter_graphics();
    gs_effect_destroy(m->effect);
    obs_leave_graphics();
    bfree(m->uuid);
    bfree(m);
}

static void *create(obs_data_t *s, obs_source_t *self)
{
    struct motion *m=bzalloc(sizeof(*m));
    m->self=self;
    atomic_init(&m->last,0);
    atomic_init(&m->rms,-100);
    atomic_init(&m->peak_db,-100);
    obs_enter_graphics();
    m->effect=gs_effect_create(effect_source,"bouncy-elastic.effect",NULL);
    obs_leave_graphics();
    if (!m->effect) { destroy(m); return NULL; }
    m->meter=obs_volmeter_create(OBS_FADER_LOG);
    if (!m->meter) { destroy(m); return NULL; }
    obs_volmeter_add_callback(m->meter,levels,m);
    update(m,s);
    return m;
}

static bool effect_active(obs_source_t *src, const char *name)
{
    obs_source_t *f=obs_source_get_filter_by_name(src,name);
    if (!f) return false;
    bool active=obs_source_enabled(f);
    obs_source_release(f);
    return active;
}

// Use the original preview's RMS/opening pairs, independently of body motion.
static float articulation(float db, float threshold)
{
    float v=powf(10.0f,(db-threshold-42.0f)/20.0f);
    const float rms[]={.016f,.027f,.045f,.075f,.13f};
    const float lip[]={0,.10f,.44f,.75f,1};
    if (v<=rms[0]) return 0;
    for (int i=1;i<5;i++) {
        if (v<rms[i]) {
            float t=(v-rms[i-1])/(rms[i]-rms[i-1]);
            return lip[i-1]+(lip[i]-lip[i-1])*t;
        }
    }
    return 1;
}

static void tick(void *ptr,float dt)
{
    struct motion *m=ptr;
    if ((m->retry-=dt)<=0) {
        m->retry=1;
        if (!m->mic || obs_weak_source_expired(m->mic)) attach(m);
    }
    if (obs_source_enabled(m->self)) {
        obs_source_t *p=obs_filter_get_parent(m->self);
        m->custom_face=p && !effect_active(p,"Rosto meme") && !effect_active(p,"Olhos saltados - sem pausa");
    }
    float peak=atomic_exchange(&m->peak_db,-100);
    uint64_t last=atomic_load(&m->last);
    float db=last && os_gettime_ns()-last<110000000ULL ? atomic_load(&m->rms) : -100;
    float level=smooth((db-m->threshold)/21);
    // The difference of fast and slow envelopes follows syllables, not a fixed beat.
    m->fast=follow(m->fast,level,dt,.027f);
    m->slow=follow(m->slow,level,dt,.125f);
    m->delay=follow(m->delay,m->fast,dt,.065f);
    float accent=1.28f*(m->fast-m->slow)+.38f*(m->fast-m->delay)+.18f*m->fast;
    m->strain=follow(m->strain,.173f*tanhf(2.85f*accent),dt,.022f);
    // Follow the body's voice level for quiet syllables; preserve A on louder ones.
    float lip=fmaxf(articulation(db,m->threshold),.52f*sqrtf(level));
    m->mouth=follow(m->mouth,lip,dt,.021f);
    // Only rescue an isolated onset after silence. No retrigger during speech.
    m->transient=follow(m->transient,0,dt,.038f);
    if (m->quiet>=.090f && peak>=m->threshold+12 && m->mouth<.10f &&
        last && os_gettime_ns()-last<110000000ULL)
        m->transient=.16f+.05f*smooth((peak-m->threshold-12)/10);
    m->quiet=(peak>=m->threshold+12 || lip>.05f) ? 0 : fminf(.1f,m->quiet+dt);
    m->clock=fmodf(m->clock+dt,17.0f);
}

static uint32_t height(void *ptr)
{
    struct motion *m=ptr;
    obs_source_t *target=obs_filter_get_target(m->self);
    uint32_t h=target?obs_source_get_base_height(target):0;
    return h ? h+22 : 0;
}

static void render(void *ptr, gs_effect_t *unused)
{
    struct motion *m=ptr;
    obs_source_t *target=obs_filter_get_target(m->self);
    if (!target) return;
    uint32_t w=obs_source_get_base_width(target), h=obs_source_get_base_height(target);
    if (!w || !h) return;
    if (!obs_source_process_filter_begin(m->self,GS_RGBA,OBS_NO_DIRECT_RENDERING)) return;
    float blink=1-smooth(fabsf(fmodf(m->clock,4.25f)-1.76f)/.115f);
    float idle=(1-smooth(m->slow*5))*(.5f-.5f*cosf(m->clock*3.6959914f));
#define SET(k,v) gs_effect_set_float(gs_effect_get_param_by_name(m->effect,k),v)
    SET("stretch",m->strain);
    SET("breathing",idle);
    SET("opening",fmaxf(m->mouth,m->transient));
    SET("blink",blink);
    SET("pad",22.0f/h);
    SET("custom_face",(m->custom_face && w==757 && h==624)?1.0f:0.0f);
#undef SET
    gs_blend_state_push();
    gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
    obs_source_process_filter_end(m->self,m->effect,w,h+22);
    gs_blend_state_pop();
}

struct change { bool elastic; int count; };
static bool switch_pair(void *ptr, obs_source_t *source)
{
    struct change *c=ptr;
    if (strcmp(obs_source_get_unversioned_id(source),"image_reaction_source")) return true;
    obs_source_t *light=obs_source_get_filter_by_name(source,LIGHT);
    obs_source_t *elastic=obs_source_get_filter_by_name(source,ELASTIC);
    if (light && elastic && !strcmp(obs_source_get_id(elastic),ELASTIC_ID) &&
        !strcmp(obs_source_get_id(light),"shader_filter")) {
        if (!c->count) c->elastic=!obs_source_enabled(elastic);
        obs_source_set_enabled(c->elastic?light:elastic,false);
        obs_source_set_enabled(c->elastic?elastic:light,true);
        c->count++;
    }
    obs_source_release(light);
    obs_source_release(elastic);
    return true;
}

static void change_mode(void *unused)
{
    struct change c={0};
    obs_enum_sources(switch_pair,&c);
    blog(LOG_INFO,"[BouncyOBS] %s (%d fontes)",c.elastic?ELASTIC:LIGHT,c.count);
    if (c.count) obs_frontend_save();
}

static bool clicked(obs_properties_t *p,obs_property_t *button,void *data)
{
    change_mode(NULL);
    return false;
}
static bool audio_item(void *list,obs_source_t *src)
{
    if (obs_source_get_output_flags(src)&OBS_SOURCE_AUDIO)
        obs_property_list_add_string(list,obs_source_get_name(src),obs_source_get_uuid(src));
    return true;
}
static obs_properties_t *properties(void *data)
{
    obs_properties_t *p=obs_properties_create();
    obs_properties_add_button2(p,"alternar",BUTTON,clicked,data);
    obs_property_t *list=obs_properties_add_list(p,"mic_uuid","Fonte de áudio",OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(list,"Sem áudio","");
    obs_enum_sources(audio_item,list);
    obs_properties_add_float_slider(p,"threshold","Limiar de fala (dB)",-70,-15,.5);
    return p;
}
static void defaults(obs_data_t *settings) { obs_data_set_default_double(settings,"threshold",-42); }
static const char *name(void *unused) { return ELASTIC; }
static struct obs_source_info info={
    .id=ELASTIC_ID,.type=OBS_SOURCE_TYPE_FILTER,.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_SRGB,
    .get_name=name,.create=create,.destroy=destroy,.update=update,
    .get_height=height,.video_tick=tick,.video_render=render,
    .get_defaults=defaults,.get_properties=properties
};
bool obs_module_load(void)
{
    obs_register_source(&info);
    return true;
}
void obs_module_post_load(void)
{
    obs_frontend_add_tools_menu_item(BUTTON,change_mode,NULL);
    blog(LOG_INFO,"[BouncyOBS] %s",BUTTON);
}
