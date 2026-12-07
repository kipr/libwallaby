#include <opencv2/opencv.hpp>
#include <jpeglib.h>
#include <jerror.h>
#include <csetjmp>
#include <vector>
#include <iostream>
//#include <filesystem>

class StrictJpegDecoder {
public:
    // Set to true to reject frames with ANY warning (e.g., truncated or corrupt data).
    // Set to false to allow minor non-fatal warnings like extraneous trailing bytes.
    bool strict_mode = true;

    cv::Mat decodeValidFrame(const std::vector<uint8_t>& jpeg_buffer) {
        if (jpeg_buffer.empty()) {
            return cv::Mat();
        }

        struct jpeg_decompress_struct cinfo;
        CustomErrorMgr jerr;

        cinfo.err = jpeg_std_error(&jerr.pub);
        jerr.pub.emit_message = &StrictJpegDecoder::emitMessageCallback;
        jerr.pub.error_exit = &StrictJpegDecoder::errorExitCallback;
        cinfo.client_data = this;

        // Jump here on any fatal error OR rejected warning
        if (setjmp(jerr.setjmp_buffer)) {
            jpeg_destroy_decompress(&cinfo);
            return cv::Mat(); // Signal caller to discard/delete this frame
        }

        jpeg_create_decompress(&cinfo);
        jpeg_mem_src(&cinfo, jpeg_buffer.data(), jpeg_buffer.size());

        if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
            jpeg_destroy_decompress(&cinfo);
            return cv::Mat();
        }

        cinfo.out_color_space = JCS_RGB;
        jpeg_start_decompress(&cinfo);

        cv::Mat img_rgb(cinfo.output_height, cinfo.output_width, CV_8UC3);
        while (cinfo.output_scanline < cinfo.output_height) {
            uint8_t* row_ptr = img_rgb.ptr<uint8_t>(cinfo.output_scanline);
            jpeg_read_scanlines(&cinfo, &row_ptr, 1);
        }

        // Verify the entire image finished cleanly without premature EOI
        jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);

        cv::Mat img_bgr;
        cv::cvtColor(img_rgb, img_bgr, cv::COLOR_RGB2BGR);
        return img_bgr;
    }

private:
    struct CustomErrorMgr {
        struct jpeg_error_mgr pub;
        jmp_buf setjmp_buffer;
    };

    static void emitMessageCallback(j_common_ptr cinfo, int msg_level) {
        auto* self = static_cast<StrictJpegDecoder*>(cinfo->client_data);
        auto* myerr = reinterpret_cast<CustomErrorMgr*>(cinfo->err);

 	char buffer[JMSG_LENGTH_MAX]; // JMSG_LENGTH_MAX is typically 200
        (*cinfo->err->format_message)(cinfo, buffer);

        cinfo->err->num_warnings++;

        // msg_level < 0 indicates a warning (e.g., Corrupt JPEG data, Premature end)
        if (msg_level < 0) {
            // Optional: Allow benign warnings (like JWRN_EXTRANEOUS_DATA) if desired
            //if (!self->strict_mode && cinfo->err->msg_code == JWRN_EXTRANEOUS_DATA) {
            //    return;
            //}
		std::cerr << "[JPEG Warning] (code " << cinfo->err->msg_code << "): "
				<< buffer << std::endl;

            // Abort decompression immediately and jump to cleanup
            longjmp(myerr->setjmp_buffer, 1);
        }
    }

    static void errorExitCallback(j_common_ptr cinfo) {
        auto* myerr = reinterpret_cast<CustomErrorMgr*>(cinfo->err);
	std::cerr << "[JPEG Error Exit] " << std::endl;
        longjmp(myerr->setjmp_buffer, 1);
    }
};

