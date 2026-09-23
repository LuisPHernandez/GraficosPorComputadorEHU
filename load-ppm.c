#include <stdio.h>
#include <stdlib.h>

int load_ppm(
    char *file,
    unsigned char **buffer_ptr,
    int *width_ptr,
    int *height_ptr
)
{
    char line[40];
    int length;
    int value;
    FILE *image_file;

    image_file = fopen(file, "rb");

    if (image_file == NULL)
    {
        *width_ptr = 0;
        *height_ptr = 0;
        *buffer_ptr = NULL;

        return -1;
    }

    /* Read the file format. */
    length = fscanf(image_file, "%[^\n]\n", line);

    if (length > 0)
    {
        if (line[0] == 'P' && line[1] == '6')
        {
            printf("Correct format\n");
        }
        else
        {
            *width_ptr = 0;
            *height_ptr = 0;
            *buffer_ptr = NULL;

            printf("The format must be P6\n");

            fclose(image_file);
            return -1;
        }
    }

    /* Read the image dimensions. */
    length = fscanf(image_file, "%[^\n]\n", line);

    if (length > 0)
    {
        length = sscanf(line, "%d %d", width_ptr, height_ptr);

        if (length == 2)
        {
            printf(
                "Dimensions read successfully: %d, %d\n",
                *width_ptr,
                *height_ptr
            );
        }
        else
        {
            *width_ptr = 0;
            *height_ptr = 0;
            *buffer_ptr = NULL;

            printf("Error while reading the dimensions\n");

            fclose(image_file);
            return -1;
        }
    }

    /* Read the maximum color value. */
    length = fscanf(image_file, "%[^\n]\n", line);

    if (length > 0)
    {
        length = sscanf(line, "%d", &value);

        if (length == 1)
        {
            printf("Maximum color value read: %d\n", value);
        }
        else
        {
            *width_ptr = 0;
            *height_ptr = 0;
            *buffer_ptr = NULL;

            printf("Error while reading the color information\n");

            fclose(image_file);
            return -1;
        }
    }

    length = (*width_ptr) * (*height_ptr) * 3;

    *buffer_ptr = malloc(length);

    if (*buffer_ptr == NULL)
    {
        *width_ptr = 0;
        *height_ptr = 0;

        printf("Unable to allocate the image buffer\n");

        fclose(image_file);
        return -1;
    }

    value = (int)fread(
        *buffer_ptr,
        1,
        length,
        image_file
    );

    fclose(image_file);

    if (value != length)
    {
        *width_ptr = 0;
        *height_ptr = 0;

        free(*buffer_ptr);
        *buffer_ptr = NULL;

        printf(
            "Error while filling the buffer: bytes read = %d, "
            "expected bytes = %d\n",
            value,
            length
        );

        return -1;
    }

    printf("Buffer read successfully\n");

    return 1;
}


/*
int main(int argc, char *argv[])
{
    int width;
    int height;
    unsigned char *buffer;

    load_ppm(
        "joseba-eskiatzen.ppm",
        &buffer,
        &width,
        &height
    );

    printf(
        "Image loaded! Its dimensions are %d by %d\n",
        width,
        height
    );

    free(buffer);

    return 0;
}
*/