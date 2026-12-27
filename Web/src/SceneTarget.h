#pragma once
#include "FrameBudget.h"

// Only the world is scaled. Text, hit testing and GLKit's presentation stay in native pixels.
struct SceneTarget {
    GLuint fbo=0,color=0,depth=0;
    GLint dest=0;
    int w=0,h=0,fullW=0,fullH=0;
    bool drawing=false,failed=false;
    void release(){
        if(color)glDeleteRenderbuffers(1,&color);
        if(depth)glDeleteRenderbuffers(1,&depth);
        if(fbo)glDeleteFramebuffers(1,&fbo);
        color=depth=fbo=0;
        w=h=0;
    }
    void begin(int width,int height,bool enhanced,bool multisample) {
        float s=frameBudget.scale(width,height);
        if(!enhanced || multisample || s>=.995f || failed){
            if(fbo)release();
            return;
        }
        fullW=width;fullH=height;
        int x=std::max(1,int(width*s+.5f)),y=std::max(1,int(height*s+.5f));
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&dest);
        if(w!=x || h!=y){
            release();
            w=x;h=y;
            glGenFramebuffers(1,&fbo);
            glBindFramebuffer(GL_FRAMEBUFFER,fbo);
            auto allocate=[&](GLuint& buffer,GLenum attachment,GLenum format){
                glGenRenderbuffers(1,&buffer);
                glBindRenderbuffer(GL_RENDERBUFFER,buffer);
                glRenderbufferStorage(GL_RENDERBUFFER,format,w,h);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER,attachment,GL_RENDERBUFFER,buffer);
            };
            GLint original=0;
            glGetIntegerv(GL_RENDERBUFFER_BINDING,&original);
            allocate(color,GL_COLOR_ATTACHMENT0,GL_RGBA8);
            allocate(depth,GL_DEPTH_ATTACHMENT,GL_DEPTH_COMPONENT24);
            glBindRenderbuffer(GL_RENDERBUFFER,original);
            GLenum err=glGetError();
            if(err!=GL_NO_ERROR||!fbo||glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
                glBindFramebuffer(GL_FRAMEBUFFER,dest);
                release();failed=true;
                return;
            }
        }else glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glViewport(0,0,w,h);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        drawing=true;
    }
    void resolve(){
        if(!drawing)return;
        GLenum depthAttachment=GL_DEPTH_ATTACHMENT;
        glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&depthAttachment);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,dest);
        glBlitFramebuffer(0,0,w,h,0,0,fullW,fullH,GL_COLOR_BUFFER_BIT,GL_LINEAR);
        glBindFramebuffer(GL_FRAMEBUFFER,dest);
        glViewport(0,0,fullW,fullH);
        drawing=false;
    }
};
inline SceneTarget sceneTarget;
