/* Windows Imaging Component is used through its C COM interface. */
#include "fauna.h"
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void photo_free(Photo *p) { free(p->rgba); memset(p, 0, sizeof(*p)); }
int photo_has_alpha(const Photo *p) {
    size_t count = (size_t)p->width * p->height;
    for (size_t i=0; i<count; ++i) if (p->rgba[i*4+3] < 250) return 1;
    return 0;
}
int photo_write(const wchar_t *path, const Photo *p, wchar_t *error) {
    FILE *f = _wfopen(path, L"wb"); uint32_t header[3] = {0x31475246, p->width, p->height};
    if (!f) { fs_error(error,L"사진 임시 파일을 쓸 수 없습니다."); return 0; }
    size_t n = (size_t)p->width*p->height*4;
    int ok = fwrite(header, 4, 3, f)==3 && fwrite(p->rgba, 1, n, f)==n;
    if (fclose(f)) ok=0;
    if (!ok) fs_error(error,L"사진 파일 쓰기에 실패했습니다.");
    return ok;
}
int photo_read(const wchar_t *path, Photo *p, wchar_t *error) {
    FILE *f = _wfopen(path,L"rb"); uint32_t h[3]; memset(p,0,sizeof(*p));
    if (!f) goto bad;
    if (fread(h,4,3,f)!=3 || h[0]!=0x31475246 || !h[1] || !h[2] || h[1]>8192 || h[2]>8192) goto bad;
    size_t n=(size_t)h[1]*h[2]*4;
    p->rgba=malloc(n); if (!p->rgba) goto bad;
    if (fread(p->rgba,1,n,f)!=n || fgetc(f)!=EOF) goto bad;
    p->width=h[1]; p->height=h[2]; fclose(f); return 1;
bad:
    if(f) fclose(f); photo_free(p); fs_error(error,L"배경 분리 결과가 손상되었습니다."); return 0;
}

int photo_load(const wchar_t *path, Photo *p, wchar_t *error) {
    IWICImagingFactory *factory=NULL; IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL; IWICBitmapFlipRotator *rotate=NULL;
    IWICFormatConverter *convert=NULL; IWICBitmapScaler *scale=NULL;
    IWICMetadataQueryReader *meta=NULL; IWICBitmapSource *source=NULL;
    UINT w=0,h=0; HRESULT hr; memset(p,0,sizeof(*p));
    HRESULT init=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    hr=CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&factory);
    if (FAILED(hr)) goto done;
    hr=IWICImagingFactory_CreateDecoderFromFilename(factory,path,NULL,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder);
    if (FAILED(hr)) goto done;
    hr=IWICBitmapDecoder_GetFrame(decoder,0,&frame); if (FAILED(hr)) goto done;
    hr=IWICBitmapFrameDecode_GetSize(frame,&w,&h); if(FAILED(hr)||!w||!h||(uint64_t)w*h>50000000) {hr=E_FAIL;goto done;}
    source=(IWICBitmapSource*)frame;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame,&meta))) {
        PROPVARIANT value; PropVariantInit(&value);
        if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(meta,L"/app1/ifd/{ushort=274}",&value)) && value.vt==VT_UI2) {
            static const WICBitmapTransformOptions transforms[9]={0,0,8,2,16,9,1,17,3};
            unsigned orientation=value.uiVal;
            if (orientation>1 && orientation<9 && SUCCEEDED(IWICImagingFactory_CreateBitmapFlipRotator(factory,&rotate))) {
                hr=IWICBitmapFlipRotator_Initialize(rotate,source,transforms[orientation]);
                if(FAILED(hr)) {PropVariantClear(&value);goto done;}
                source=(IWICBitmapSource*)rotate;
                IWICBitmapSource_GetSize(source,&w,&h);
            }
        }
        PropVariantClear(&value);
    }
    if (w>2048 || h>2048) {
        double factor=2048.0/(w>h?w:h); w=(UINT)fmax(1,w*factor); h=(UINT)fmax(1,h*factor);
        hr=IWICImagingFactory_CreateBitmapScaler(factory,&scale); if(FAILED(hr))goto done;
        hr=IWICBitmapScaler_Initialize(scale,source,w,h,WICBitmapInterpolationModeFant); if(FAILED(hr))goto done;
        source=(IWICBitmapSource*)scale;
    }
    hr=IWICImagingFactory_CreateFormatConverter(factory,&convert); if(FAILED(hr))goto done;
    hr=IWICFormatConverter_Initialize(convert,source,&GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom);
    if(FAILED(hr))goto done;
    p->rgba=malloc((size_t)w*h*4); if(!p->rgba){hr=E_OUTOFMEMORY;goto done;}
    hr=IWICFormatConverter_CopyPixels(convert,NULL,w*4,w*h*4,p->rgba);
    if(SUCCEEDED(hr)){p->width=w;p->height=h;}
done:
    if(meta)IWICMetadataQueryReader_Release(meta);
    if(convert)IWICFormatConverter_Release(convert);
    if(scale)IWICBitmapScaler_Release(scale);
    if(rotate)IWICBitmapFlipRotator_Release(rotate);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(factory)IWICImagingFactory_Release(factory);
    if(SUCCEEDED(init))CoUninitialize();
    if(FAILED(hr)){photo_free(p);fs_error(error,L"사진을 읽을 수 없습니다. JPG 또는 PNG 사진을 선택하세요.");return 0;}
    return 1;
}

int photo_prepare(const Photo *p, Photo *out, wchar_t *error) {
    /* C owns foreground crop, padding and alpha compositing. */
    uint32_t xmin=p->width,ymin=p->height,xmax=0,ymax=0;
    memset(out,0,sizeof(*out));
    for(uint32_t y=0;y<p->height;y++)for(uint32_t x=0;x<p->width;x++) {
        if(p->rgba[((size_t)y*p->width+x)*4+3]>32){
            if(x<xmin)xmin=x;if(x>xmax)xmax=x;if(y<ymin)ymin=y;if(y>ymax)ymax=y;
        }
    }
    if(xmin>xmax||ymin>ymax){fs_error(error,L"피사체를 찾지 못했습니다. 배경과 구분되는 사진을 선택하세요.");return 0;}
    uint32_t w=xmax-xmin+1,h=ymax-ymin+1;
    uint32_t side=(uint32_t)ceil((w>h?w:h)/0.85), ox=(side-w)/2,oy=(side-h)/2;
    out->rgba=malloc((size_t)side*side*4);if(!out->rgba){fs_error(error,L"사진 처리 메모리가 부족합니다.");return 0;}
    out->width=out->height=side;
    for(size_t i=0;i<(size_t)side*side;i++){memset(out->rgba+4*i,128,3);out->rgba[4*i+3]=255;}
    for(uint32_t y=0;y<h;y++)for(uint32_t x=0;x<w;x++) {
        const unsigned char *s=p->rgba+((size_t)(y+ymin)*p->width+x+xmin)*4;
        unsigned char *d=out->rgba+((size_t)(y+oy)*side+x+ox)*4;
        for(int c=0;c<3;c++)d[c]=(unsigned char)((s[c]*s[3]+128*(255-s[3])+127)/255);
    }
    return 1;
}
