// SPDX-License-Identifier: GPL-2.0-or-later
#include <obs-module.h>
#include <graphics/image-file.h>
#include <util/platform.h>
#include <stdatomic.h>
#include <math.h>
#include <string.h>
#include "effect.h"

OBS_DECLARE_MODULE()
MODULE_EXPORT const char *obs_module_description(void) { return "BouncyOBS 1.0.0 | Avatar reativo"; }
static const char *name(void *unused) { (void)unused; return "BouncyOBS • Avatar reativo"; }

typedef struct {
    gs_image_file_ex_t frame[2];
    char *path[2], *mic;
    gs_effect_t *fx;
    obs_volmeter_t *meter;
    obs_weak_source_t *attached;
    _Atomic float db;
    _Atomic uint64_t last;
    float threshold, smoothness, bounce_height, bounce_speed, bounce_elasticity;
    float voice_threshold, idle_height, idle_period, idle_inhale, idle_body, attack, release;
    float phase, cycle, mouth, envelope, retry, demo;
    bool shake_on, idle_on, preview, reset[2], unloaded, unload, linear, speaking;
    uint32_t cx, cy;
    obs_source_t *source;
} Avatar;

static float bound(float n,float lo,float hi) { return fminf(hi,fmaxf(lo,n)); }
static float ease(float n) { n=bound(n,0,1); return n*n*(3-2*n); }
static void level(void *data,const float *mag,const float *peak,const float *input)
{
    (void)mag; (void)input;
    Avatar *a=data;
    float v=-100;
    for (int i=0;i<MAX_AUDIO_CHANNELS;i++) v=fmaxf(v,peak[i]);
    atomic_store(&a->db,v);
    atomic_store(&a->last,os_gettime_ns());
}
static void connect_mic(Avatar *a)
{
    obs_volmeter_detach_source(a->meter);
    obs_weak_source_release(a->attached);
    a->attached=NULL;
    atomic_store(&a->last,0);
    if (!a->mic || !*a->mic) return;
    obs_source_t *src=obs_get_source_by_uuid(a->mic);
    if (src && obs_volmeter_attach_source(a->meter,src))
        a->attached=obs_source_get_weak_source(src);
    obs_source_release(src);
}
static void load_frame(Avatar *a,int i)
{
    gs_image_file_ex_t *im=&a->frame[i];
    obs_enter_graphics();
    gs_image_file_ex_free(im);
    memset(im,0,sizeof(*im));
    obs_leave_graphics();
    if (!a->unloaded && a->path[i] && *a->path[i]) {
        gs_image_file_ex_init(im,a->path[i],a->linear?GS_IMAGE_ALPHA_PREMULTIPLY_SRGB:GS_IMAGE_ALPHA_PREMULTIPLY);
        obs_enter_graphics();
        gs_image_file_ex_init_texture(im);
        obs_leave_graphics();
    }
}
static void dimensions(Avatar *a)
{
    gs_image_file_ex_t *im=&a->frame[a->frame[0].texture?0:1];
    a->cx=im->cx;
    a->cy=im->cy;
}
static void update(void *data,obs_data_t *s)
{
    Avatar *a=data;
    const char *mic=obs_data_get_string(s,"audio_source");
    if (!a->mic || strcmp(mic,a->mic)) {
        bfree(a->mic);
        a->mic=bstrdup(mic);
        connect_mic(a);
    }
    bool linear=obs_data_get_bool(s,"linear_alpha");
    bool reload=a->linear!=linear || a->unloaded;
    a->linear=linear;
    a->unloaded=false;
    a->unload=obs_data_get_bool(s,"unload");
    a->reset[0]=obs_data_get_bool(s,"anim_reset_1");
    a->reset[1]=obs_data_get_bool(s,"anim_reset_2");
    for (int i=0;i<2;i++) {
        const char *p=obs_data_get_string(s,i?"file2":"file1");
        if (!reload && a->path[i] && !strcmp(a->path[i],p)) continue;
        bfree(a->path[i]);
        a->path[i]=bstrdup(p);
        load_frame(a,i);
    }
    dimensions(a);
#define READ(k,l,h) a->k=bound((float)obs_data_get_double(s,#k),l,h)
    READ(threshold,-90,0); READ(smoothness,0,1);
    READ(bounce_height,0,100); READ(bounce_speed,0.1f,10); READ(bounce_elasticity,0,0.15f);
    READ(voice_threshold,-90,0); READ(idle_height,0,100); READ(idle_period,0.3f,15);
    READ(idle_inhale,10,90); READ(idle_body,0,95); READ(attack,10,2000); READ(release,10,3000);
#undef READ
    a->idle_on=obs_data_get_bool(s,"idle_on");
    a->shake_on=obs_data_get_bool(s,"shake_on");
    a->preview=obs_data_get_bool(s,"preview");
}
static void destroy(void *data)
{
    Avatar *a=data;
    if (a->meter) {
        obs_volmeter_remove_callback(a->meter,level,a);
        obs_volmeter_destroy(a->meter);
    }
    obs_weak_source_release(a->attached);
    obs_enter_graphics();
    for (int i=0;i<2;i++) {
        gs_image_file_ex_free(&a->frame[i]);
        bfree(a->path[i]);
    }
    gs_effect_destroy(a->fx);
    obs_leave_graphics();
    bfree(a->mic);
    bfree(a);
}
static void *create(obs_data_t *s,obs_source_t *source)
{
    Avatar *a=bzalloc(sizeof(*a));
    a->source=source;
    atomic_init(&a->db,-100);
    atomic_init(&a->last,0);
    obs_enter_graphics();
    a->fx=gs_effect_create(effect_source,"bouncy-avatar.effect",NULL);
    obs_leave_graphics();
    a->meter=obs_volmeter_create(OBS_FADER_LOG);
    if (!a->fx || !a->meter) { destroy(a); return NULL; }
    obs_volmeter_add_callback(a->meter,level,a);
    update(a,s);
    return a;
}
static void tick(void *data,float dt)
{
    Avatar *a=data;
    bool hide=a->unload && !obs_source_showing(a->source);
    if (hide!=a->unloaded) {
        a->unloaded=hide;
        for(int i=0;i<2;i++) load_frame(a,i);
        if (!hide) dimensions(a);
    }
    if (hide) return;
    a->retry-=dt;
    if (a->retry<=0) {
        a->retry=1;
        if (a->mic && *a->mic && (!a->attached || obs_weak_source_expired(a->attached))) connect_mic(a);
    }
    for (int i=0;i<2;i++) {
        gs_image_file_ex_t *im=&a->frame[i];
        if (im->is_animated_gif && gs_image_file_ex_tick(im,(uint64_t)(dt*1e9))) {
            obs_enter_graphics();
            gs_image_file_ex_update_texture(im);
            obs_leave_graphics();
        }
    }
    uint64_t last=atomic_load(&a->last), now=os_gettime_ns();
    float db=last && now-last<120000000ULL ? atomic_load(&a->db) : -100;
    a->demo=a->preview?fmodf(a->demo+dt,4):0;
    if (a->preview) db=a->demo<2?-20:-100;
    float target=a->shake_on ? ease((db-a->voice_threshold)/15) : 0;
    a->envelope+=bound(target-a->envelope,-1000*dt/a->release,1000*dt/a->attack);
    float open=db>=a->threshold ? 1 : 0;
    int active=open>0;
    if (active!=a->speaking) {
        a->speaking=active;
        gs_image_file_ex_t *im=&a->frame[active];
        if (a->reset[active] && im->is_animated_gif) {
            im->cur_time=0;
            im->cur_frame=im->cur_loop=0;
            obs_enter_graphics();
            gs_image_file_ex_update_texture(im);
            obs_leave_graphics();
        }
    }
    a->mouth+=(open-a->mouth)*(1-expf(-dt/(0.004f+a->smoothness*(open?0.025f:0.075f))));
    a->phase=fmodf(a->phase+dt*a->bounce_speed,1);
    a->cycle=fmodf(a->cycle+dt/a->idle_period,1);
}
static gs_image_file_ex_t *base(Avatar *a) { if(a->frame[0].texture) return &a->frame[0]; return a->frame[1].texture ? &a->frame[1] : NULL; }
static uint32_t width(void *data) { return ((Avatar *)data)->cx; }
static uint32_t margin(Avatar *a) { return (uint32_t)ceilf(fmaxf(a->bounce_height,a->idle_height)); }
static uint32_t height(void *data) { Avatar *a=data; return a->cy?a->cy+margin(a):0; }
static void render(void *data,gs_effect_t *unused)
{
    (void)unused;
    Avatar *a=data;
    gs_image_file_ex_t *im=base(a);
    if (!im || !im->cy) return;
    float mix=ease(a->envelope);
    float lift=sinf(3.14159265f*a->phase);
    lift*=lift;
    float inhale=a->idle_inhale*0.01f;
    float t=fminf(a->cycle/inhale,(1-a->cycle)/(1-inhale));
    float breath=a->idle_on ? (1-mix)*a->idle_height*(0.5f-0.5f*cosf(3.14159265f*t)) : 0;
    bool srgb=gs_framebuffer_srgb_enabled();
    gs_enable_framebuffer_srgb(true);
    gs_blend_state_push();
    gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
#define PARAM(k) gs_effect_get_param_by_name(a->fx,k)
    gs_effect_set_texture_srgb(PARAM("idleTex"),im->texture);
    gs_effect_set_texture_srgb(PARAM("talkTex"),a->frame[1].texture?a->frame[1].texture:im->texture);
    gs_effect_set_float(PARAM("mouth"),a->mouth);
    gs_effect_set_float(PARAM("padding"),(float)margin(a)/im->cy);
    gs_effect_set_float(PARAM("jump"),a->bounce_height*mix*lift/im->cy);
    gs_effect_set_float(PARAM("squash"),a->bounce_elasticity*mix*(1-lift)*(1-lift));
    gs_effect_set_float(PARAM("breath"),breath/im->cy);
    gs_effect_set_float(PARAM("torso"),a->idle_body*0.01f);
#undef PARAM
    while (gs_effect_loop(a->fx,"Draw")) gs_draw_sprite(im->texture,0,width(a),height(a));
    gs_blend_state_pop();
    gs_enable_framebuffer_srgb(srgb);
}

static bool audio_item(void *list,obs_source_t *s)
{
    if (obs_source_get_output_flags(s)&OBS_SOURCE_AUDIO)
        obs_property_list_add_string(list,obs_source_get_name(s),obs_source_get_uuid(s));
    return true;
}
static void defaults(obs_data_t *s)
{
#define D(key,v) obs_data_set_default_double(s,#key,v)
    D(threshold,-38.7); D(smoothness,0.9); D(voice_threshold,-54);
    D(bounce_height,22); D(bounce_speed,3.9); D(bounce_elasticity,0.038);
    D(idle_height,22); D(idle_period,1.7); D(idle_inhale,49); D(idle_body,66);
    D(attack,150); D(release,350);
#undef D
    obs_data_set_default_bool(s,"shake_on",true);
    obs_data_set_default_bool(s,"idle_on",true);
}
static obs_properties_t *properties(void *data)
{
    (void)data;
    obs_properties_t *p=obs_properties_create(), *g=obs_properties_create();
    const char *ext="Imagens (*.png *.webp *.jpg *.jpeg *.gif *.bmp)";
    obs_properties_add_path(g,"file1","Em repouso",OBS_PATH_FILE,ext,NULL);
    obs_properties_add_path(g,"file2","Falando (opcional)",OBS_PATH_FILE,ext,NULL);
    obs_properties_add_bool(g,"anim_reset_1","Reiniciar GIF ao voltar ao repouso");
    obs_properties_add_bool(g,"anim_reset_2","Reiniciar GIF ao começar a falar");
    obs_properties_add_bool(g,"unload","Descarregar imagens enquanto a fonte estiver oculta");
    obs_properties_add_bool(g,"linear_alpha","Aplicar alfa em espaço linear");
    obs_property_t *list=obs_properties_add_list(g,"audio_source","Microfone ou fonte de áudio",OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_STRING);
    obs_property_list_add_string(list,"Sem áudio","");
    obs_enum_sources(audio_item,list);
    obs_properties_add_bool(g,"preview","Testar sem microfone (alterna a cada 2 s)");
#define S(k,label,lo,hi,step) obs_properties_add_float_slider(g,#k,label,lo,hi,step)
    S(threshold,"Abrir a boca (dB)",-90,0,0.1);
    S(smoothness,"Suavidade da boca",0,1,0.01);
    obs_properties_add_group(p,"input","Imagens e voz",OBS_GROUP_NORMAL,g);
    g=obs_properties_create();
    S(voice_threshold,"Sensibilidade da voz (dB)",-90,0,0.5);
    S(bounce_height,"Altura do pulo (px)",0,100,0.5);
    S(bounce_speed,"Velocidade (pulos/s)",0.1,10,0.1);
    S(bounce_elasticity,"Elasticidade",0,0.15,0.001);
    obs_properties_add_group(p,"shake_on","Tremer ao falar (pulo vertical)",OBS_GROUP_CHECKABLE,g);
    g=obs_properties_create();
    S(idle_height,"Intensidade (px)",0,100,0.5);
    S(idle_period,"Duração do ciclo (s)",0.3,15,0.1);
    S(idle_inhale,"Tempo inspirando (%)",10,90,1);
    S(idle_body,"Movimento do tronco (%)",0,95,1);
    obs_properties_add_group(p,"idle_on","Ativar respiração",OBS_GROUP_CHECKABLE,g);
    g=obs_properties_create();
    S(attack,"Entrada da fala (ms)",10,2000,10);
    S(release,"Volta ao repouso (ms)",10,3000,10);
    obs_properties_add_group(p,"transition","Transição suave",OBS_GROUP_NORMAL,g);
#undef S
    return p;
}
static struct obs_source_info info={
    .id="bouncy_avatar", .type=OBS_SOURCE_TYPE_INPUT,
    .output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_CUSTOM_DRAW|OBS_SOURCE_SRGB,
    .get_name=name,.create=create,.destroy=destroy,.update=update,
    .get_width=width,.get_height=height,.video_tick=tick,.video_render=render,
    .get_defaults=defaults,.get_properties=properties
};
bool obs_module_load(void)
{
    obs_register_source(&info);
    blog(LOG_INFO,"[BouncyOBS] 1.0.0");
    return true;
}
