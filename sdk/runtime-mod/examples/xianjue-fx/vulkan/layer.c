/*
Copyright (c) 2026 xixiyii
Xianjue FX is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan
PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details.
*/
#line 1
// Single device, 1280x720 single-sample, serial graphics recording in the QA host.
// Use an independent depth snapshot because the game's HUD can reuse the scene depth.
#define VK_NO_PROTOTYPES
#include <vulkan/vk_layer.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "shaders.h"
#define WATCH(X) X(CmdBindVertexBuffers) X(CreateImage) X(CreateImageView) X(CreateFramebuffer) X(CreatePipelineLayout) \
 X(CreateGraphicsPipelines) X(UpdateDescriptorSets) X(CmdBindPipeline) X(CmdBindDescriptorSets) \
 X(CmdBeginRenderPass) X(CmdEndRenderPass) X(CmdDraw) X(CmdDrawIndexed) X(QueuePresentKHR) X(DestroyDevice) \
 X(DestroyImage) X(DestroyImageView) X(DestroyFramebuffer) X(DestroyPipeline)
#define NEED(X) WATCH(X) X(CreateBuffer) X(GetBufferMemoryRequirements) X(BindBufferMemory) X(DestroyBuffer) X(CmdUpdateBuffer) X(GetImageMemoryRequirements) X(AllocateMemory) X(BindImageMemory) \
 X(CreateDescriptorSetLayout) X(CreateDescriptorPool) X(AllocateDescriptorSets) X(CreateShaderModule) \
 X(DestroyShaderModule) X(CmdPipelineBarrier) X(CmdCopyImage) X(DestroyDescriptorSetLayout) \
 X(DestroyDescriptorPool) X(DestroyPipelineLayout) X(FreeMemory)
#define FIELD(n) static PFN_vk##n n;
NEED(FIELD)
static VkDevice dev;
static VkInstance inst;
static PFN_vkGetInstanceProcAddr gi;
static PFN_vkGetDeviceProcAddr gd;
static PFN_GetPhysicalDeviceProcAddr gp;
static VkPhysicalDeviceMemoryProperties props;
static FILE *logfile;
#define LOG(...) do{if(logfile){fprintf(logfile,__VA_ARGS__);fflush(logfile);}}while(0)
#define TRY(expr) do{VkResult status=(expr);if(status){LOG("error %d at %d\n",status,__LINE__);return 0;}}while(0)
/* Windows Relink adapter. Copy a whole triangle list from the game thread.
 * vkCmdUpdateBuffer records a copy, no mapped pointers survive the call. */
#include <stdatomic.h>
enum { MAX_VERTS=49152, STRIDE=20 };
static VkDeviceMemory streamMemory;
static VkBuffer streamBuffer;
static unsigned char pending[MAX_VERTS*STRIDE];
static unsigned pendingCount,drawCount;
static atomic_flag streamLock=ATOMIC_FLAG_INIT;
static _Thread_local VkBuffer originalBuffer;
static _Thread_local VkDeviceSize originalOffset;
static _Thread_local VkCommandBuffer vertexCommand;
__declspec(dllexport) int XjRelinkSubmitV1(const void *vertices,unsigned n){
    if(n>MAX_VERTS || n%3 || (n&&!vertices))return 0;
    if(atomic_flag_test_and_set_explicit(&streamLock,memory_order_acquire))return 0;
    if(n)memcpy(pending,vertices,n*STRIDE);
    pendingCount=n;
    atomic_flag_clear_explicit(&streamLock,memory_order_release);
    return 1;
}
static int makeStream(void){
    VkBufferCreateInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size=sizeof pending,.usage=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    TRY(CreateBuffer(dev,&info,NULL,&streamBuffer));
    VkMemoryRequirements req;
    GetBufferMemoryRequirements(dev,streamBuffer,&req);
    unsigned t=0;
    while(t<props.memoryTypeCount&&(!(req.memoryTypeBits&(1u<<t))||!(props.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))t++;
    if(t==props.memoryTypeCount)return 0;
    VkMemoryAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=t};
    TRY(AllocateMemory(dev,&alloc,NULL,&streamMemory));
    TRY(BindBufferMemory(dev,streamBuffer,streamMemory,0));
    return 1;
}
static void stageStream(VkCommandBuffer cb){
    if(atomic_flag_test_and_set_explicit(&streamLock,memory_order_acquire))return;
    unsigned bytes=pendingCount*STRIDE;
    if(bytes){
        VkMemoryBarrier dep={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            .srcAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT|VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT};
        CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT|VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&dep,0,NULL,0,NULL);
        for(unsigned i=0;i<bytes;i+=65536)
            CmdUpdateBuffer(cb,streamBuffer,i,bytes-i>65536?65536:bytes-i,pending+i);
        dep.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        dep.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
        CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,1,&dep,0,NULL,0,NULL);
        drawCount=pendingCount;
    }
    pendingCount=0;
    atomic_flag_clear_explicit(&streamLock,memory_order_release);
}
static void VKAPI_CALL xCmdBindVertexBuffers(VkCommandBuffer cb,uint32_t first,uint32_t n,
                                             const VkBuffer *b,const VkDeviceSize *offset){
    if(!first&&n){originalBuffer=b[0];originalOffset=offset[0];vertexCommand=cb;}
    CmdBindVertexBuffers(cb,first,n,b,offset);
}

static VkImage atlas,copy;
static VkImageView atlasView,copyView;
static VkDeviceMemory memory;
static VkDescriptorSet smoke,depthSet;
static VkDescriptorSetLayout slot;
static VkDescriptorPool pool;
static VkPipelineLayout uiLayout,layout;
static VkPipeline ui,fx;
static VkFormat format;
static unsigned frame,best,draws,painted,missed;
static int enabled;
__declspec(dllexport) volatile unsigned XjRenderState632;
static unsigned gap632,missed632,ok632;
static void publish632(unsigned bits){__atomic_store_n(&XjRenderState632,bits,__ATOMIC_RELEASE);}
__declspec(dllexport) unsigned XjRelinkStatusV1(void){
    return __atomic_load_n(&XjRenderState632,__ATOMIC_ACQUIRE);
}
static _Thread_local VkPipeline bound;
static _Thread_local VkDescriptorSet texture;
typedef struct {VkImage image; VkFormat fmt;unsigned width,height;} Depth;
static unsigned sceneWidth,sceneHeight;
static Depth images[32];
static struct {VkImageView view; Depth z;} views[64];
static struct {VkFramebuffer fb; Depth z;} buffers[256];
static _Thread_local Depth target;
#define EACH(i,a) for(unsigned i=0;i<sizeof(a)/sizeof(a[0]);i++)
#define CREATE(name,T) static VkResult VKAPI_CALL xCreate##name(VkDevice d,const Vk##name##CreateInfo *p,const VkAllocationCallbacks *a,T *o)
CREATE(Image,VkImage){
    VkResult r=CreateImage(d,p,a,o);
    if(r||!enabled)return r;
    if(p->extent.width==1536&&p->extent.height==1920&&p->format==VK_FORMAT_R8G8B8A8_UNORM){
        atlas=*o;LOG("atlas found\n");
    }
    if((p->usage&VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)&&p->extent.width>=960&&p->extent.height>=540&&p->extent.width<=4096&&p->extent.height<=2160&&p->extent.width*9==p->extent.height*16&&p->samples==1&&(p->usage&VK_IMAGE_USAGE_TRANSFER_SRC_BIT)){
        (void)0;
        EACH(i,images)if(!images[i].image){images[i]=(Depth){*o,p->format,p->extent.width,p->extent.height};break;}
    }
    return r;
}
CREATE(ImageView,VkImageView){
    VkResult r=CreateImageView(d,p,a,o);
    if(r||!enabled)return r;
    if(p->image==atlas)atlasView=*o;
    if((p->subresourceRange.aspectMask&VK_IMAGE_ASPECT_DEPTH_BIT)&&!p->subresourceRange.baseMipLevel&&!p->subresourceRange.baseArrayLayer){
        EACH(i,images)if(images[i].image==p->image){
            EACH(j,views)if(!views[j].view){views[j].view=*o;views[j].z=images[i];break;}
            break;
        }
    }
    return r;
}
CREATE(Framebuffer,VkFramebuffer){
    VkResult r=CreateFramebuffer(d,p,a,o);
    if(r||!enabled||!p->pAttachments||p->attachmentCount<2||p->width<960||p->height<540)return r;
    VkImageView last=p->pAttachments[p->attachmentCount-1];
    EACH(i,views)if(views[i].view==last){
        EACH(j,buffers)if(!buffers[j].fb){buffers[j].fb=*o;buffers[j].z=views[i].z;break;}
        break;
    }
    return r;
}
#define DROP(n) static void VKAPI_CALL xDestroy##n(VkDevice d,Vk##n h,const VkAllocationCallbacks *a)
DROP(Image){
    if(h==atlas)atlas=NULL;
    EACH(i,images)if(images[i].image==h)images[i].image=NULL;
    DestroyImage(d,h,a);
}
DROP(ImageView){
    if(h==atlasView){atlasView=NULL;smoke=NULL;}
    EACH(i,views)if(views[i].view==h)views[i].view=NULL;
    DestroyImageView(d,h,a);
}
DROP(Framebuffer){
    EACH(i,buffers)if(buffers[i].fb==h)buffers[i].fb=NULL;
    DestroyFramebuffer(d,h,a);
}
DROP(Pipeline){
    if(ui==h)ui=NULL;
    DestroyPipeline(d,h,a);
}
static int makeSlot(void){
    VkDescriptorSetLayoutBinding b={0,VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,1,VK_SHADER_STAGE_FRAGMENT_BIT,NULL};
    VkDescriptorSetLayoutCreateInfo l={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&b};
    TRY(CreateDescriptorSetLayout(dev,&l,NULL,&slot));
    VkDescriptorPoolSize s={b.descriptorType,1};
    VkDescriptorPoolCreateInfo p={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&s};
    TRY(CreateDescriptorPool(dev,&p,NULL,&pool));
    VkDescriptorSetAllocateInfo alloc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&slot};
    TRY(AllocateDescriptorSets(dev,&alloc,&depthSet));
    return 1;
}
CREATE(PipelineLayout,VkPipelineLayout){
    VkResult r=CreatePipelineLayout(d,p,a,o);
    if(r||!enabled||layout||p->setLayoutCount!=2||p->pushConstantRangeCount!=1||
       p->pPushConstantRanges->size!=16||p->pPushConstantRanges->stageFlags!=VK_SHADER_STAGE_VERTEX_BIT)return r;
    VkDescriptorSetLayout sets[]={p->pSetLayouts[0],p->pSetLayouts[1],slot};
    VkPipelineLayoutCreateInfo c=*p;c.setLayoutCount=3;c.pSetLayouts=sets;
    if(!CreatePipelineLayout(dev,&c,NULL,&layout))uiLayout=*o;
    (void)0;
    return r;
}
static VkResult VKAPI_CALL xCreateGraphicsPipelines(VkDevice d,VkPipelineCache cache,uint32_t n,const VkGraphicsPipelineCreateInfo *p,const VkAllocationCallbacks *a,VkPipeline *o){
    VkResult r=CreateGraphicsPipelines(d,cache,n,p,a,o);
    if(r||!enabled)return r;
    for(unsigned j=0;j<n;j++){
        const VkPipelineVertexInputStateCreateInfo *v=p[j].pVertexInputState;
        if(!uiLayout||p[j].layout!=uiLayout||p[j].stageCount!=2||!v||v->vertexBindingDescriptionCount!=1||
           v->pVertexBindingDescriptions->stride!=20||v->vertexAttributeDescriptionCount!=3)continue;
        ui=o[j];if(fx)continue;
        VkGraphicsPipelineCreateInfo c=p[j];
        VkPipelineShaderStageCreateInfo stages[]={c.pStages[0],c.pStages[1]};
        c.pStages=stages;c.layout=layout;
        unsigned k=0;
        for(;k<2;k++){
            int vs=stages[k].stage==VK_SHADER_STAGE_VERTEX_BIT;
            VkShaderModuleCreateInfo m={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=vs?sizeof vert:sizeof frag,.pCode=vs?vert:frag};
            if(CreateShaderModule(dev,&m,NULL,&stages[k].module))break;
        }
        if(k==2) {
            VkResult ok=CreateGraphicsPipelines(dev,VK_NULL_HANDLE,1,&c,NULL,&fx);
            LOG("pipeline result %d\n",ok);
        }
        while(k)DestroyShaderModule(dev,stages[--k].module,NULL);
    }
    return r;
}
static void VKAPI_CALL xUpdateDescriptorSets(VkDevice d,uint32_t n,const VkWriteDescriptorSet *p,uint32_t count,const VkCopyDescriptorSet *q){
    UpdateDescriptorSets(d,n,p,count,q);
    if(atlasView)for(unsigned j=0;j<n;j++)if(p[j].descriptorType==VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE&&p[j].descriptorCount==1&&p[j].pImageInfo->imageView==atlasView){
        smoke=p[j].dstSet;LOG("texture registered\n");
    }
}
static int initCopy(VkFormat fmt){
    sceneWidth=target.width; sceneHeight=target.height;
    LOG("scene %ux%u\n",sceneWidth,sceneHeight);
    VkImageCreateInfo i={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=fmt,
        .extent={sceneWidth,sceneHeight,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,
        .usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT};
    TRY(CreateImage(dev,&i,NULL,&copy));
    VkMemoryRequirements req;
    GetImageMemoryRequirements(dev,copy,&req);
    unsigned t=0;
    while(t<props.memoryTypeCount&&(!(req.memoryTypeBits&(1u<<t))||!(props.memoryTypes[t].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))t++;
    if(t==props.memoryTypeCount)return 0;
    VkMemoryAllocateInfo m={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=t};
    TRY(AllocateMemory(dev,&m,NULL,&memory));
    TRY(BindImageMemory(dev,copy,memory,0));
    VkImageViewCreateInfo v={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=copy,.viewType=VK_IMAGE_VIEW_TYPE_2D_ARRAY,.format=fmt,
        .subresourceRange={VK_IMAGE_ASPECT_DEPTH_BIT,0,1,0,1}};
    TRY(CreateImageView(dev,&v,NULL,&copyView));
    VkDescriptorImageInfo info={NULL,copyView,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=depthSet,.descriptorCount=1,
        .descriptorType=VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,.pImageInfo=&info};
    UpdateDescriptorSets(dev,1,&write,0,NULL);
    format=fmt;
    LOG("snapshot ready fmt %d\n",fmt);
    return 1;
}
static void snapshot(VkCommandBuffer cb){
    int virgin=!copy; if(!copy&&!initCopy(target.fmt)){enabled=0;return;}
    if(format!=target.fmt||sceneWidth!=target.width||sceneHeight!=target.height)return;
    VkImageAspectFlags mask=VK_IMAGE_ASPECT_DEPTH_BIT;
    if(format>=VK_FORMAT_D16_UNORM_S8_UINT&&format<=VK_FORMAT_D32_SFLOAT_S8_UINT)mask|=VK_IMAGE_ASPECT_STENCIL_BIT;
    VkImageMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=copy,
        .subresourceRange={mask,0,1,0,1}};
    if(virgin){
        VkImageMemoryBarrier init=b;
        init.subresourceRange.baseArrayLayer=0;init.subresourceRange.layerCount=1;
        init.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        init.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,NULL,0,NULL,1,&init);
    }
    VkMemoryBarrier m={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT,.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT};
    CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,1,&m,0,NULL,1,&b);
    VkImageCopy region={.srcSubresource={VK_IMAGE_ASPECT_DEPTH_BIT,0,0,1},.dstSubresource={VK_IMAGE_ASPECT_DEPTH_BIT,0,0,1},.extent={sceneWidth,sceneHeight,1}};
    CmdCopyImage(cb,target.image,VK_IMAGE_LAYOUT_GENERAL,copy,b.newLayout,1,&region);
    b.oldLayout=b.newLayout;b.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    CmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&b);
    stageStream(cb);
    best=draws;

}

static void VKAPI_CALL xCmdBeginRenderPass(VkCommandBuffer cb,const VkRenderPassBeginInfo *p,VkSubpassContents how){
    CmdBeginRenderPass(cb,p,how);
    bound=NULL;texture=NULL;target.image=NULL;draws=0;
    if(enabled)EACH(i,buffers)if(buffers[i].fb==p->framebuffer){target=buffers[i].z;break;}
}
static void VKAPI_CALL xCmdEndRenderPass(VkCommandBuffer cb){
    CmdEndRenderPass(cb);
    if(enabled&&target.image&&draws>=12&&draws>best)snapshot(cb);
    target.image=NULL;
}
static void VKAPI_CALL xCmdBindPipeline(VkCommandBuffer cb,VkPipelineBindPoint type,VkPipeline pipeline){
    if(type==VK_PIPELINE_BIND_POINT_GRAPHICS)bound=pipeline;
    CmdBindPipeline(cb,type,pipeline);
}
static void VKAPI_CALL xCmdBindDescriptorSets(VkCommandBuffer cb,VkPipelineBindPoint type,VkPipelineLayout l,uint32_t first,uint32_t n,const VkDescriptorSet *s,uint32_t nc,const uint32_t *offsets){
    if(first==0&&n&&type==VK_PIPELINE_BIND_POINT_GRAPHICS)texture=s[0];
    CmdBindDescriptorSets(cb,type,l,first,n,s,nc,offsets);
}
static void VKAPI_CALL xCmdDraw(VkCommandBuffer cb,uint32_t n,uint32_t count,uint32_t first,uint32_t start){
    draws++;CmdDraw(cb,n,count,first,start);
}
static void VKAPI_CALL xCmdDrawIndexed(VkCommandBuffer cb,uint32_t n,uint32_t count,uint32_t first,int32_t base,uint32_t start){
    draws++;
    if(smoke&&texture==smoke&&bound==ui){
        if(!drawCount)return;
        if(!enabled||!best||!fx||vertexCommand!=cb||!originalBuffer){missed++;missed632++;return;}
        CmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,fx);
        CmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,2,1,&depthSet,0,NULL);
        VkDeviceSize zero=0;
        CmdBindVertexBuffers(cb,0,1,&streamBuffer,&zero);
        CmdDraw(cb,drawCount,1,0,0);
        CmdBindVertexBuffers(cb,0,1,&originalBuffer,&originalOffset);
        drawCount=0;
        CmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,ui);
        if(painted%120==0)LOG("effect frame %u\n",frame);
        painted++;missed632=0;
        return;
    }
    CmdDrawIndexed(cb,n,count,first,base,start);
}
static VkResult VKAPI_CALL xQueuePresentKHR(VkQueue q,const VkPresentInfoKHR *info){
    if(best)gap632=0;else if(gap632<5)gap632++;
    if(painted!=ok632)missed632=0;
    else if(drawCount&&best&&missed632<3)missed632++;

    if(!best&&gap632>=5)missed632=0;
    publish632((enabled?1u:0u)|(ui&&fx&&layout?2u:0u)|(copy&&gap632<4?4u:0u)|
               (smoke?8u:0u)|(logfile?16u:0u)|(missed632>=3?64u:0u));
    ok632=painted;
    frame++;best=0;drawCount=0;
    return QueuePresentKHR(q,info);
}
static void VKAPI_CALL xDestroyDevice(VkDevice d,const VkAllocationCallbacks *a){
    publish632(0);
    LOG("frames %u painted %u missed %u\n",frame,painted,missed);
    if(streamBuffer)DestroyBuffer(d,streamBuffer,NULL);
    if(streamMemory)FreeMemory(d,streamMemory,NULL);
    if(fx)DestroyPipeline(d,fx,NULL);
    if(layout)DestroyPipelineLayout(d,layout,NULL);
    if(pool)DestroyDescriptorPool(d,pool,NULL);
    if(slot)DestroyDescriptorSetLayout(d,slot,NULL);
    if(copyView)DestroyImageView(d,copyView,NULL);
    if(copy)DestroyImage(d,copy,NULL);
    if(memory)FreeMemory(d,memory,NULL);
    DestroyDevice(d,a);
    if(logfile){fclose(logfile);logfile=NULL;}
}
static VkResult VKAPI_CALL xCreateInstance(const VkInstanceCreateInfo *p,const VkAllocationCallbacks *a,VkInstance *o){
    VkLayerInstanceCreateInfo *c=(void*)p->pNext;
    while(c&&(c->sType!=VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO||c->function!=VK_LAYER_LINK_INFO))c=(void*)c->pNext;
    if(!c)return VK_ERROR_INITIALIZATION_FAILED;
    gi=c->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    gp=c->u.pLayerInfo->pfnNextGetPhysicalDeviceProcAddr;
    c->u.pLayerInfo=c->u.pLayerInfo->pNext;
    PFN_vkCreateInstance create=(PFN_vkCreateInstance)gi(NULL,"vkCreateInstance");
    VkResult r=create(p,a,o);
    if(!r)inst=*o;
    return r;
}
static VkResult VKAPI_CALL xCreateDevice(VkPhysicalDevice phys,const VkDeviceCreateInfo *p,const VkAllocationCallbacks *a,VkDevice *o){
    VkLayerDeviceCreateInfo *c=(void*)p->pNext;
    while(c&&(c->sType!=VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO||c->function!=VK_LAYER_LINK_INFO))c=(void*)c->pNext;
    if(!c)return VK_ERROR_INITIALIZATION_FAILED;
    gd=c->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    PFN_vkCreateDevice create=(PFN_vkCreateDevice)c->u.pLayerInfo->pfnNextGetInstanceProcAddr(inst,"vkCreateDevice");
    c->u.pLayerInfo=c->u.pLayerInfo->pNext;
    VkResult r=create(phys,p,a,o);
    if(r)return r;
    dev=*o;
#define GET(n) n=(PFN_vk##n)gd(dev,"vk"#n);
    NEED(GET)
    if(1){
        if(getenv("XJFX_DIAGNOSTICS"))logfile=fopen("xj_depth.log","w");
        ((PFN_vkGetPhysicalDeviceMemoryProperties)gi(inst,"vkGetPhysicalDeviceMemoryProperties"))(phys,&props);
        enabled=makeSlot()&&makeStream();LOG("device ready %d\n",enabled);
    }
    return r;
}
#define MATCH(n) if(!strcmp(name,"vk"#n))return (PFN_vkVoidFunction)x##n;
static PFN_vkVoidFunction VKAPI_CALL xGetDeviceProcAddr(VkDevice d,const char *name){
    MATCH(GetDeviceProcAddr)
    WATCH(MATCH)
    return gd?gd(d,name):NULL;
}
static PFN_vkVoidFunction VKAPI_CALL xGetInstanceProcAddr(VkInstance i,const char *name){
    MATCH(GetInstanceProcAddr)
    MATCH(GetDeviceProcAddr)
    MATCH(CreateInstance)
    MATCH(CreateDevice)
    WATCH(MATCH)
    return gi?gi(i,name):NULL;
}
static PFN_vkVoidFunction VKAPI_CALL physical(VkInstance i,const char *name){
    return gp?gp(i,name):NULL;
}
__declspec(dllexport) VkResult VKAPI_CALL ridgeNegotiate(VkNegotiateLayerInterface *v){
    if(v->loaderLayerInterfaceVersion<2)return VK_ERROR_INITIALIZATION_FAILED;
    v->loaderLayerInterfaceVersion=2;
    v->pfnGetInstanceProcAddr=xGetInstanceProcAddr;
    v->pfnGetDeviceProcAddr=xGetDeviceProcAddr;
    v->pfnGetPhysicalDeviceProcAddr=physical;
    return VK_SUCCESS;
}
