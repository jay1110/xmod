// Front-end scenes. Keep the artwork fixed and move only the thin haze.
// Use plain ET stages so the original fixed-function renderer also works.
xmod/menu/bunker
{
    nomipmaps
    nopicmip
    {
        clampmap gfx/xmod_ui/scenes/bunker.tga
        rgbGen identity
    }
    {
        clampmap gfx/xmod_ui/scenes/bunker.tga
        blendFunc add
        rgbGen wave sin 0.06 0.044 0.15 0.19
    }
    {
        map textures/skies_sd/battery_clouds.tga
        blendFunc GL_SRC_ALPHA GL_ONE
        rgbGen const ( 0.041 0.052 0.062 )
        tcMod scale 1.24 0.84
        tcMod scroll 0.012 -0.003
    }
}

xmod/menu/storm
{
    nomipmaps
    nopicmip
    {
        clampmap gfx/xmod_ui/scenes/storm.tga
        rgbGen identity
    }
    {
        clampmap gfx/xmod_ui/scenes/storm.tga
        blendFunc add
        rgbGen wave sin -0.34 0.53 0 0.097
    }
    {
        map textures/skies_sd/battery_clouds.tga
        blendFunc GL_SRC_ALPHA GL_ONE
        rgbGen const ( 0.036 0.052 0.080 )
        tcMod scale 1.45 0.9
        tcMod scroll -0.014 -0.002
    }
}

// The sign uses the red insignia on the bunker scene, with courtyard lighting.
xmod/menu/sign
{
    nomipmaps
    nopicmip
    {
        clampmap gfx/xmod_ui/scenes/bunker.tga
        rgbGen const ( 0.80 0.72 0.78 )
    }
}

xmod/menu/coast
{
    nomipmaps
    nopicmip
    {
        clampmap gfx/xmod_ui/scenes/coast.tga
        rgbGen identity
    }
    {
        clampmap gfx/xmod_ui/scenes/coast.tga
        blendFunc add
        rgbGen wave sin 0.026 0.024 0 0.081
    }
    {
        map textures/skies_sd/goldrush_clouds.tga
        blendFunc GL_SRC_ALPHA GL_ONE
        rgbGen const ( 0.085 0.040 0.014 )
        tcMod scale 1.4 1
        tcMod scroll 0.007 0.002
    }
}

xmod/menu/oasis
{
    nomipmaps
    nopicmip
    {
        clampmap gfx/xmod_ui/scenes/oasis.tga
        rgbGen identity
    }
    {
        clampmap gfx/xmod_ui/scenes/oasis.tga
        blendFunc add
        rgbGen wave sin 0.044 0.031 0 0.14
    }
    {
        map textures/skies_sd/battery_clouds.tga
        blendFunc GL_SRC_ALPHA GL_ONE
        rgbGen const ( 0.042 0.038 0.033 )
        tcMod scale 1.1 0.8
        tcMod scroll -0.006 0.002
    }
}
