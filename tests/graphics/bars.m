// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// How many of these pictures of tests/graphics/cards.c have bars that are not straight.
#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
int main(int n,char**v){ int bad=0,white=0; for(int i=1;i<n;i++) @autoreleasepool{ CGImageSourceRef s=CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@(v[i])],0); CGImageRef m=s?CGImageSourceCreateImageAtIndex(s,0,0):0; if(!m)continue; size_t w=CGImageGetWidth(m),h=CGImageGetHeight(m); uint8_t*p=calloc(w*h,4); CGContextRef c=CGBitmapContextCreate(p,w,h,8,w*4,CGColorSpaceCreateDeviceRGB(),kCGImageAlphaPremultipliedLast); CGContextDrawImage(c,CGRectMake(0,0,w,h),m);
 long off=0,all=0,lit=0; for(size_t x=4;x+4<w;x+=8){ int a=p[(h/2*w+x)*4+1]; lit+=a>128; for(size_t y=2;y+2<h;y+=5){ all++; if(abs(p[(y*w+x)*4+1]-a)>24)off++; } } if(lit<20)white++; if(off*50>all){ if(bad++<6)printf("%s: %zux%zu %ld of %ld off\n",v[i],w,h,off,all);} CGContextRelease(c); free(p);} printf("%d pictures, %d sheared, %d without bars\n",n-1,bad,white); }
