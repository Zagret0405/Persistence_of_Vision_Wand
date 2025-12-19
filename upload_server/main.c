#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>  // for uint8_t

// --- STB libraries ---
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"

// target height for POV wand
#define TARGET_HEIGHT 72

// ----------------------------------------------------------------------
// Helper: write a single color channel as a 2D C array
// ----------------------------------------------------------------------
void write_channel_array( FILE       *fp,
                          const char *array_name,
                          uint8_t    *data,
                          int         width,
                          int         height,
                          int         offset )
{
  fprintf( fp, "const uint8_t %s[IMG_HEIGHT][IMG_WIDTH] = {\n", array_name );

  for ( int y = 0; y < height; y++ ) {
    fprintf( fp, "    {" );
    for ( int x = 0; x < width; x++ ) {
      int index   = ( y * width + x ) * 3 + offset;
      uint8_t val = data[ index ];
      fprintf( fp, "%3u", val );
      if ( x < width - 1 ) fprintf( fp, ", " );
    }
    fprintf( fp, "}, // Row %d\n", y );
  }
  fprintf( fp, "};\n\n" );
}


void write_rgb_planes_bin( const char *filename,
                           uint8_t    *data,
                           int         width,
                           int         height )
{
  FILE *fp = fopen( filename, "wb" );
  if ( !fp ) {
    fprintf( stderr, "Error: cannot open %s for write\n", filename );
    return;
  }

  uint16_t h = (uint16_t) height;
  uint16_t w = (uint16_t) width;

  // 小端写入 H, W
  uint8_t header[4];
  header[0] = (uint8_t)( h & 0xff );
  header[1] = (uint8_t)( (h >> 8) & 0xff );
  header[2] = (uint8_t)( w & 0xff );
  header[3] = (uint8_t)( (w >> 8) & 0xff );
  fwrite( header, 1, 4, fp );

  // R 平面
  for ( int y = 0; y < height; y++ ) {
    for ( int x = 0; x < width; x++ ) {
      int idx = ( y * width + x ) * 3 + 0;
      fwrite( &data[idx], 1, 1, fp );
    }
  }

  // G 平面
  for ( int y = 0; y < height; y++ ) {
    for ( int x = 0; x < width; x++ ) {
      int idx = ( y * width + x ) * 3 + 1;
      fwrite( &data[idx], 1, 1, fp );
    }
  }

  // B 平面
  for ( int y = 0; y < height; y++ ) {
    for ( int x = 0; x < width; x++ ) {
      int idx = ( y * width + x ) * 3 + 2;
      fwrite( &data[idx], 1, 1, fp );
    }
  }

  fclose( fp );
  printf( "Wrote rgb_planes.bin (%d x %d)\n", width, height );
}

// ----------------------------------------------------------------------
// main
// ----------------------------------------------------------------------
int main( int argc, char **argv )
{
  const char *input_filename  = NULL;
  const char *output_filename = "image_data.h";

  if ( argc < 2 ) {
    fprintf( stderr,
             "Usage: %s <input_image> [output_header]\n"
             "Example: %s upload.png image_data.h\n",
             argv[0], argv[0] );
    return 1;
  }

  input_filename = argv[1];
  if ( argc >= 3 ) {
    output_filename = argv[2];
  }

  printf( "Input image : %s\n", input_filename );
  printf( "Output header: %s\n", output_filename );

  int      width, height, channels;
  uint8_t *img_data = stbi_load( input_filename,
                                 &width, &height, &channels,
                                 3 ); // force 3 channels (RGB)

  if ( img_data == NULL ) {
    fprintf( stderr,
             "Error: failed to load image '%s'\n",
             input_filename );
    return 1;
  }

  printf( "Loaded image: %d x %d\n", width, height );

  int new_height = TARGET_HEIGHT;
  int new_width  = (int) ( (float) width / (float) height * (float) new_height );

  printf( "Resizing to: %d x %d\n", new_width, new_height );

  uint8_t *resized_data = (uint8_t *) malloc( new_width * new_height * 3 );
  if ( !resized_data ) {
    fprintf( stderr, "Error: malloc failed\n" );
    stbi_image_free( img_data );
    return 1;
  }

  stbir_resize_uint8_linear(
      img_data, width, height, 0,
      resized_data, new_width, new_height, 0,
      STBIR_RGB
  );


  write_rgb_planes_bin( "rgb_planes.bin", resized_data, new_width, new_height );

  FILE *fp = fopen( output_filename, "w" );
  if ( !fp ) {
    fprintf( stderr, "Error: could not create %s\n", output_filename );
    free( resized_data );
    stbi_image_free( img_data );
    return 1;
  }

  fprintf( fp, "#ifndef IMAGE_DATA_H\n" );
  fprintf( fp, "#define IMAGE_DATA_H\n\n" );
  fprintf( fp, "#include <stdint.h>\n\n" );
  fprintf( fp, "#define IMG_HEIGHT %d\n", new_height );
  fprintf( fp, "#define IMG_WIDTH  %d\n\n", new_width );

  printf( "Generating R array...\n" );
  write_channel_array( fp, "image_r", resized_data, new_width, new_height, 0 );
  printf( "Generating G array...\n" );
  write_channel_array( fp, "image_g", resized_data, new_width, new_height, 1 );
  printf( "Generating B array...\n" );
  write_channel_array( fp, "image_b", resized_data, new_width, new_height, 2 );

  fprintf( fp, "#endif // IMAGE_DATA_H\n" );

  fclose( fp );
  free( resized_data );
  stbi_image_free( img_data );

  printf( "Success! %s and rgb_planes.bin created.\n", output_filename );
  return 0;
}
