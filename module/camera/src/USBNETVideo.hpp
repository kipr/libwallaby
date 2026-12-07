//
//  USBNETvideo.hpp
//
//
//  Created by gene on 7/25/25.
//

#ifndef USBNETVideo_hpp
#define USBNETVideo_hpp

#include <arpa/inet.h>
#include <iostream>
#include <mutex>
#include <netinet/in.h>
#include <queue>
#include <stdio.h>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include <opencv2/core/core.hpp>
#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include <opencv2/opencv.hpp>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixfmt.h>
#include <libswscale/swscale.h>
}

/* Compile-time generation of the 256-entry CRC-16-CCITT (0x1021) table */

#if __cplusplus >= 201703L
static constexpr std::array<uint16_t, 256> generate_crc16_table()
{
        std::array<uint16_t, 256> table{};
        for (uint16_t i = 0; i < 256; ++i)
        {
                uint16_t crc = i << 8;
                for (int bit = 0; bit < 8; ++bit)
                {
                        if (crc & 0x8000)
                        {
                                crc = (crc << 1) ^ 0x1021;
                        }
                        else
                        {
                                crc <<= 1;
                        }
                }
                table[i] = crc;
        }
        return table;
}

static constexpr auto CRC16_TABLE = generate_crc16_table();

#elif __cplusplus >= 201403L

/* C++14 version not implemented */

#elif __cplusplus >= 201103L

// Recursive helper to compute a single CRC-16 table entry (8 bit shifts)
constexpr uint16_t compute_entry_step(uint16_t crc, int step)
{
    return (step == 0)
        ? crc
        : compute_entry_step(
              (crc & 0x8000) ? ((crc << 1) ^ 0x1021) : (crc << 1),
              step - 1);
}

constexpr uint16_t make_crc16_entry(uint8_t index)
{
    return compute_entry_step(static_cast<uint16_t>(index) << 8, 8);
}

// C++11 implementation of index_sequence
template <std::size_t... Indices>
struct index_sequence {};

template <std::size_t N, std::size_t... Indices>
struct make_index_sequence : make_index_sequence<N - 1, N - 1, Indices...> {};

template <std::size_t... Indices>
struct make_index_sequence<0, Indices...> : index_sequence<Indices...> {};

// Expand parameter pack to populate std::array at compile time
template <std::size_t... Indices>
constexpr std::array<uint16_t, 256> generate_crc16_table(index_sequence<Indices...>)
{
    return {{ make_crc16_entry(static_cast<uint8_t>(Indices))... }};
}

constexpr auto CRC16_TABLE = generate_crc16_table(make_index_sequence<256>{});

#endif

class UsbFrameProcessor
{
  std::queue<AVPacket> m_frame_data_vector;
  std::mutex m_vid_mutex;
  std::mutex m_vid_frame_mutex;
  int m_ldestw, m_ldesth;

  AVDictionary *m_av_dict_h264 = NULL;
  AVCodecContext *m_pcodec_ctx_h264;

  int m_sockfd;
  struct sockaddr_in m_cliaddr;
  struct sockaddr_in m_servaddr;

public:
  UsbFrameProcessor(const char *drone_ip_address,
                      const short unsigned int drone_port, const int destw,
                      const int desth);

  ~UsbFrameProcessor(void) throw();
  bool get_pframe_from_list(cv::OutputArray image, char* & object_list); // AVFrame& newFrame);
  std::vector<uint8_t> *  m_next_longbuf = nullptr;;

  void add_pframe_to_list(std::vector<uint8_t> * longbuf,  char * object_list);

  uint16_t compute_crc16(const std::vector<uint8_t>& data);

  char * m_next_object_list = nullptr;

private:
  void run_vfp();
  void run_vdr();
  std::thread *m_vfp_thread;
  std::thread *m_vdr_thread;

  bool m_vfp_running;
  bool m_vdr_running;
  bool m_udp_video_up;
  bool m_new_frame = false;
};

class UsbnetVideo : public cv::VideoCapture
{

public:
  UsbnetVideo(const char *drone_ip_address, const short unsigned int drone_port,
           const int destw, const int desth);
  ~UsbnetVideo();
  bool isOpened() const;
  //bool read(cv::Mat* Image) override;
  bool read(cv::OutputArray image) override;
  static char * m_object_list;
  // Stored in read-only memory (.rodata) at compile time

private:
  bool m_udp_opened;
  UsbFrameProcessor *m_data_receiver;
};

char * ai_camera_command(char * command, int bufferlength);
bool ai_camera_check();

#endif /* USBNETVideo_hpp */
