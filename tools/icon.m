// Draws an Icon Composer document (a .icon folder) as a macOS app icon, for a build without actool: the
// document's fill, then each group's layers at their scale and offset, clipped to the rounded square of the macOS
// icon grid (824 of 1024, inset 100), with the group's shadow beneath. Glass and translucency aren't drawn.
//   icon DOCUMENT.icon OUT.png
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>

static CGColorRef color_of(NSString *text) {
    // "extended-srgb:r,g,b,a" or "srgb:r,g,b,a", which Icon Composer writes.
    NSRange colon = [text rangeOfString:@":"];
    NSArray *parts = [[text substringFromIndex:colon.location + 1] componentsSeparatedByString:@","];
    if ([parts count] != 4) return NULL;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB);
    CGFloat c[4];
    for (int i = 0; i < 4; i++) c[i] = [parts[i] doubleValue];
    CGColorRef color = CGColorCreate(space, c);
    CGColorSpaceRelease(space);
    return color;
}

// The icon's rounded square: a superellipse, which is close to the continuous corners of Apple's shape.
static CGPathRef squircle(CGRect r) {
    CGMutablePathRef p = CGPathCreateMutable();
    double a = r.size.width / 2, b = r.size.height / 2, cx = CGRectGetMidX(r), cy = CGRectGetMidY(r), n = 5.0;
    for (int i = 0; i <= 720; i++) {
        double t = i * M_PI / 360, ct = cos(t), st = sin(t);
        double x = cx + a * copysign(pow(fabs(ct), 2 / n), ct), y = cy + b * copysign(pow(fabs(st), 2 / n), st);
        if (i == 0) CGPathMoveToPoint(p, NULL, x, y); else CGPathAddLineToPoint(p, NULL, x, y);
    }
    CGPathCloseSubpath(p);
    return p;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 3) { fprintf(stderr, "usage: icon DOCUMENT.icon OUT.png\n"); return 2; }
        NSString *doc = [NSString stringWithUTF8String:argv[1]];
        NSData *json = [NSData dataWithContentsOfFile:[doc stringByAppendingPathComponent:@"icon.json"]];
        NSDictionary *icon = json ? [NSJSONSerialization JSONObjectWithData:json options:0 error:NULL] : nil;
        if (![icon isKindOfClass:[NSDictionary class]]) { fprintf(stderr, "icon: no icon.json in %s\n", argv[1]); return 1; }
        const size_t side = 1024;
        const CGRect shape = CGRectMake(100, 100, 824, 824);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGContextRef g = CGBitmapContextCreate(NULL, side, side, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
        CGPathRef outline = squircle(shape);
        NSArray *groups = icon[@"groups"];
        NSDictionary *first = [groups count] ? groups[0] : nil;
        // The shadow, beneath the whole shape: neutral is black, at the group's opacity.
        double opacity = [first[@"shadow"][@"opacity"] doubleValue];
        if (first[@"shadow"] && ![first[@"shadow"][@"kind"] isEqual:@"none"]) {
            CGContextSaveGState(g);
            CGColorRef shade = CGColorCreateGenericGray(0, opacity > 0 ? opacity : 0.5);
            CGContextSetShadowWithColor(g, CGSizeMake(0, -10), 28, shade);
            CGContextAddPath(g, outline);
            CGContextSetGrayFillColor(g, 0, 1);
            CGContextFillPath(g);
            CGColorRelease(shade);
            CGContextRestoreGState(g);
        }
        CGContextSaveGState(g);
        CGContextAddPath(g, outline);
        CGContextClip(g);
        // The fill: a solid colour, or an automatic gradient from the colour, lighter above.
        id fill = icon[@"fill"];
        NSString *gradient = [fill isKindOfClass:[NSDictionary class]] ? fill[@"automatic-gradient"] : nil;
        NSString *solid = [fill isKindOfClass:[NSDictionary class]] ? fill[@"solid"] : nil;
        CGColorRef base = color_of(gradient ? gradient : solid ? solid : @"srgb:1,1,1,1");
        if (base) {
            if (gradient) {
                const CGFloat *c = CGColorGetComponents(base);
                CGFloat top[4] = { c[0] + (1 - c[0]) * 0.35, c[1] + (1 - c[1]) * 0.35, c[2] + (1 - c[2]) * 0.35, c[3] };
                CGColorRef light = CGColorCreate(CGColorGetColorSpace(base), top);
                CFArrayRef colors = (__bridge CFArrayRef)@[(__bridge id)light, (__bridge id)base];
                CGGradientRef gr = CGGradientCreateWithColors(NULL, colors, NULL);
                CGContextDrawLinearGradient(g, gr, CGPointMake(0, CGRectGetMaxY(shape)), CGPointMake(0, CGRectGetMinY(shape)), 0);
                CGGradientRelease(gr);
                CGColorRelease(light);
            } else {
                CGContextSetFillColorWithColor(g, base);
                CGContextFillRect(g, shape);
            }
            CGColorRelease(base);
        }
        // The layers, the last drawn first, as Icon Composer lists them top first: each image is its own size in
        // points at scale 1, centred, moved by its translation.
        for (NSDictionary *group in [groups reverseObjectEnumerator]) {
            for (NSDictionary *layer in [group[@"layers"] reverseObjectEnumerator]) {
                if ([layer[@"hidden"] boolValue]) continue;
                NSString *path = [[doc stringByAppendingPathComponent:@"Assets"] stringByAppendingPathComponent:layer[@"image-name"]];
                CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:path], NULL);
                CGImageRef image = src ? CGImageSourceCreateImageAtIndex(src, 0, NULL) : NULL;
                if (src) CFRelease(src);
                if (!image) { fprintf(stderr, "icon: can't read %s\n", [path UTF8String]); return 1; }
                NSDictionary *at = layer[@"position"];
                double scale = at[@"scale"] ? [at[@"scale"] doubleValue] : 1;
                NSArray *move = at[@"translation-in-points"];
                double w = CGImageGetWidth(image) * scale, h = CGImageGetHeight(image) * scale;
                double dx = [move count] == 2 ? [move[0] doubleValue] : 0, dy = [move count] == 2 ? [move[1] doubleValue] : 0;
                CGContextSaveGState(g);
                CGContextSetInterpolationQuality(g, kCGInterpolationHigh);
                double layer_opacity = layer[@"opacity"] ? [layer[@"opacity"] doubleValue] : 1;
                CGContextSetAlpha(g, layer_opacity);
                CGContextDrawImage(g, CGRectMake((side - w) / 2 + dx, (side - h) / 2 - dy, w, h), image);
                CGContextRestoreGState(g);
                CGImageRelease(image);
            }
        }
        CGContextRestoreGState(g);
        CGImageRef out = CGBitmapContextCreateImage(g);
        CGImageDestinationRef d = CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[2]]],
            CFSTR("public.png"), 1, NULL);
        CGImageDestinationAddImage(d, out, NULL);
        bool ok = CGImageDestinationFinalize(d);
        CFRelease(d); CGImageRelease(out); CGPathRelease(outline); CGContextRelease(g); CGColorSpaceRelease(space);
        return ok ? 0 : 1;
    }
}
