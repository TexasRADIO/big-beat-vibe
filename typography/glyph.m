#import <Cocoa/Cocoa.h>
int main(){@autoreleasepool{
CGColorSpaceRef cs=CGColorSpaceCreateDeviceGray();unsigned char buf[512*128];
CGContextRef ctx=CGBitmapContextCreate(buf,512,128,8,512,cs,(CGBitmapInfo)kCGImageAlphaNone);
CGContextSetGrayFillColor(ctx,1,1);
char txt[256];int size;
while(scanf("%d %255[^\n]",&size,txt)==2){@autoreleasepool{
memset(buf,0,sizeof(buf));NSFont *f=[NSFont fontWithName:@"Avenir-Heavy" size:size];assert(f);
NSAttributedString *str=[[NSAttributedString alloc]initWithString:[NSString stringWithUTF8String:txt] attributes:@{NSFontAttributeName:f,NSForegroundColorAttributeName:NSColor.whiteColor}];
CTLineRef l=CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)str);CGContextSetTextPosition(ctx,10,40);CTLineDraw(l,ctx);CFRelease(l);
int lo=512,hi=0;for(int i=0;i<512*128;i++)if(buf[i]>105){lo=MIN(i%512,lo);hi=MAX(i%512,hi);}
assert(hi>=lo);printf("%d\n",hi-lo+1);
for(int y=0;y<128;y++)fwrite(buf+512*y+lo,1,hi-lo+1,stdout);
}}
}return 0;}
